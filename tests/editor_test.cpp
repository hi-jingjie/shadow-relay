#include "editor.hpp"
#include "progress.hpp"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

using namespace relay;
namespace fs = std::filesystem;

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << message << '\n';
    }
}

class TempDirectory {
public:
    TempDirectory() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto prefix = fs::temp_directory_path() / ("shadow-relay-editor-test-" + std::to_string(stamp));
        for (int attempt = 0; attempt < 100; ++attempt) {
            path = prefix;
            path += "-" + std::to_string(attempt);
            if (fs::create_directory(path)) return;
        }
        throw std::runtime_error("Could not create the editor test directory");
    }

    ~TempDirectory() {
        std::error_code error;
        fs::remove_all(path, error);
    }

    fs::path path;
};

void checkPaintAndReset() {
    LevelEditor editor;
    const auto initial = editor.layout();
    expect(editor.issue() == LayoutIssue::None, "A fresh editor should have a valid layout");

    for (Position outside : {Position{-1, 0}, {0, -1}, {columns, 0}, {0, rows}}) {
        expect(!editor.paint(outside, '.'), "Painting outside the grid should fail");
    }
    expect(!editor.paint({0, 0}, '?') && !editor.paint({0, 0}, '\0') && editor.layout() == initial,
           "Rejected paints should leave the layout intact");

    for (char tile : std::string("#.SEaAbBcC")) {
        expect(editor.paint({columns - 1, rows - 1}, tile) && editor.layout().back().back() == tile,
               "The editor should support every palette tile on the grid boundary");
    }
    editor.reset();
    expect(editor.layout() == initial, "Reset should restore the playable starter layout");
}

void checkLayoutValidation() {
    LevelEditor editor;
    const auto initial = editor.layout();
    expect(editor.paint({0, 0}, 'S') && editor.paint({1, 0}, 'E') &&
               editor.layout()[0][0] == 'S' && editor.layout()[0][1] == 'E' &&
               editor.issue() == LayoutIssue::None,
           "Painting a new start or exit should relocate the existing one");
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            const char original = initial[y][x];
            if ((original == 'S' || original == 'E') && !(y == 0 && x < 2)) {
                expect(editor.layout()[y][x] == '.', "Relocating a marker should leave floor at its old location");
            }
        }
    }

    expect(editor.paint({0, 0}, '.') && editor.issue() == LayoutIssue::StartCount,
           "The editor should report a missing start");
    expect(editor.paint({0, 0}, 'S') && editor.paint({1, 0}, '.') && editor.issue() == LayoutIssue::ExitCount,
           "The editor should report a missing exit");
    expect(editor.paint({1, 0}, 'E') && editor.paint({2, 0}, 'B') && editor.issue() == LayoutIssue::GatePair,
           "The editor should report a gate without its matching plate");
    expect(editor.paint({3, 0}, 'b') && editor.issue() == LayoutIssue::None,
           "Adding the matching plate should fix a gate-pair issue");
}

void checkPersistence(const fs::path& path) {
    LevelEditor editor;
    expect(LevelEditor::load(path).layout() == editor.layout(), "A missing draft should load the starter layout");
    expect(editor.save(path), "Saving should create the draft and its missing parent directory");

    expect(editor.paint({0, 0}, 'C') && editor.issue() == LayoutIssue::GatePair,
           "An unfinished layout should remain editable");
    expect(editor.save(path), "An unfinished layout should replace the previous draft");
    const auto reopened = LevelEditor::load(path);
    expect(reopened.layout() == editor.layout() && reopened.issue() == LayoutIssue::GatePair,
           "An unfinished layout and its validation issue should survive reopening");

#ifdef _WIN32
    HANDLE readLock = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(readLock != INVALID_HANDLE_VALUE, "The test should be able to hold the saved draft open");
    if (readLock != INVALID_HANDLE_VALUE) {
        editor.reset();
        expect(!editor.save(path), "Saving should fail if the previous draft cannot be replaced");
        CloseHandle(readLock);
        expect(LevelEditor::load(path).layout() == reopened.layout(),
               "An interrupted replacement should preserve the previous draft");
    }
#endif
}

void checkMalformedFiles(const fs::path& path) {
    const LevelEditor starter;
    std::string row(columns, '.');
    row[0] = 'S';
    row[1] = 'E';
    std::string valid = row + '\n';
    for (int y = 1; y < rows; ++y) valid += std::string(columns, '.') + '\n';

    std::ofstream(path) << valid;
    const auto external = LevelEditor::load(path);
    expect(external.layout()[0][0] == 'S' && external.layout()[0][1] == 'E' &&
               external.layout().back().back() == '.' && external.issue() == LayoutIssue::None,
           "A plain text grid should load correctly");

    for (const auto& malformed : {valid.substr(0, valid.size() - columns - 1), "SE" + valid.substr(3),
                                  valid + row + '\n', "?" + valid.substr(1)}) {
        std::ofstream(path) << malformed;
        expect(LevelEditor::load(path).layout() == starter.layout(),
               "A malformed draft should load the starter layout without retaining any partial grid");
    }
}

void checkSharing() {
    LevelEditor author;
    author.paint({0, 0}, 'S');
    author.paint({1, 0}, 'E');
    author.paint({2, 0}, 'a');
    author.paint({3, 0}, 'A');
    author.paint({4, 0}, 'b');
    author.paint({5, 0}, 'B');
    author.paint({6, 0}, 'c');
    author.paint({7, 0}, 'C');
    const auto code = author.shareCode();
    expect(code.size() == 4 + columns * rows && code.substr(0, 4) == "SR1-",
           "A playable layout should export a versioned one-line code");
    if (code.size() != 4 + columns * rows) return;

    LevelEditor recipient;
    expect(recipient.importShareCode(" \t" + code + "\r\n") && recipient.layout() == author.layout(),
           "An imported code should recreate every tile even if surrounded by whitespace");
    const auto before = recipient.layout();
    for (const auto& invalid : {std::string(), "SR2-" + code.substr(4), code.substr(0, code.size() - 1),
                                code + "0", "SR1-?" + code.substr(5), "SR1-1" + code.substr(5)}) {
        expect(!recipient.importShareCode(invalid) && recipient.layout() == before,
               "An invalid, truncated, or unplayable share code must leave the current draft intact");
    }

    author.paint({0, 0}, '.');
    expect(author.shareCode().empty(), "An unfinished draft should still save locally but cannot be shared");
}

void checkHistory() {
    LevelEditor editor;
    const auto starter = editor.layout();
    expect(!editor.canUndo() && !editor.canRedo(), "Starting the editor must not create a history entry");
    editor.beginStroke();
    editor.paint({3, 3}, '#');
    editor.paint({4, 3}, '#');
    editor.endStroke();
    const auto wall = editor.layout();
    expect(editor.undo() && editor.layout() == starter && !editor.canUndo(),
           "One undo should remove the entire mouse stroke");
    expect(editor.redo() && editor.layout() == wall, "Redo should restore the whole stroke");
    const auto code = editor.shareCode();
    editor.paint({3, 3}, 'E');
    const auto moved = editor.layout();
    expect(editor.importShareCode(code) && editor.layout() == wall, "The share code should apply the original wall");
    expect(!editor.importShareCode("SR1-invalid") && editor.undo() && editor.layout() == moved,
           "Undo after importing should restore the prior draft even after an invalid paste");
    expect(editor.redo() && editor.layout() == wall && editor.undo(), "Redo should also support imported layouts");
    editor.paint({5, 3}, '#');
    expect(!editor.canRedo(), "A new edit after undo should discard the redo branch");
    const auto final = editor.layout();
    editor.reset();
    expect(editor.undo() && editor.layout() == final, "Undo should recover a reset layout");
}

}  // namespace

int main() {
    expect(defaultEditorPath() == defaultProgressPath().parent_path() / "custom-level.txt",
           "The editor should store its draft beside campaign progress");

    const TempDirectory temp;
    checkPaintAndReset();
    checkLayoutValidation();
    checkPersistence(temp.path / "slot" / "custom-level.txt");
    checkMalformedFiles(temp.path / "malformed.txt");
    checkSharing();
    checkHistory();

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Custom level editing and draft storage passed.\n";
}
