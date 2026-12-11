#include "editor.hpp"

#include "progress.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>

namespace relay {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view sharePrefix = "SR1-";
// Each index is a digit in an SR1 code and must stay stable.
constexpr std::string_view shareTiles = "#.SEaAbBcC";

fs::path createDraftDirectory(const fs::path& parent) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto prefix = ".shadow-relay-editor-" + std::to_string(stamp) + "-";
    for (int attempt = 0; attempt < 100; ++attempt) {
        const auto candidate = parent / (prefix + std::to_string(attempt));
        std::error_code error;
        if (fs::create_directory(candidate, error)) return candidate;
        if (error) break;
    }
    return {};
}

LevelLayout starterLayout() {
    LevelLayout layout{};
    for (auto& row : layout) {
        row.fill('.');
        row.front() = '#';
        row.back() = '#';
    }
    layout.front().fill('#');
    layout.back().fill('#');
    layout[2][2] = 'S';
    layout[rows - 3][columns - 3] = 'E';
    return layout;
}

}  // namespace

LevelEditor::LevelEditor() : layout_(starterLayout()) {}

void LevelEditor::beginStroke() { strokeActive_ = true; }

void LevelEditor::endStroke() {
    strokeActive_ = false;
    strokeRecorded_ = false;
}

bool LevelEditor::canUndo() const { return !undo_.empty(); }
bool LevelEditor::canRedo() const { return !redo_.empty(); }

bool LevelEditor::undo() {
    endStroke();
    if (!canUndo()) return false;
    redo_.push_back(layout_);
    layout_ = undo_.back();
    undo_.pop_back();
    return true;
}

bool LevelEditor::redo() {
    endStroke();
    if (!canRedo()) return false;
    undo_.push_back(layout_);
    layout_ = redo_.back();
    redo_.pop_back();
    return true;
}

void LevelEditor::changeLayout(const LevelLayout& next) {
    if (next == layout_) return;
    if (!strokeRecorded_) {
        undo_.push_back(layout_);
        redo_.clear();
        strokeRecorded_ = strokeActive_;
    }
    layout_ = next;
}

bool LevelEditor::paint(Position tile, char value) {
    if (tile.x < 0 || tile.x >= columns || tile.y < 0 || tile.y >= rows || !isLayoutTile(value)) {
        return false;
    }
    auto next = layout_;
    if (value == 'S' || value == 'E') {
        for (auto& row : next) std::replace(row.begin(), row.end(), value, '.');
    }
    next[tile.y][tile.x] = value;
    changeLayout(next);
    return true;
}

void LevelEditor::reset() {
    endStroke();
    changeLayout(starterLayout());
}

LayoutIssue LevelEditor::issue() const {
    return validateLayout(layout_);
}

std::string LevelEditor::shareCode() const {
    if (issue() != LayoutIssue::None) return {};

    std::string code(sharePrefix);
    code.reserve(sharePrefix.size() + columns * rows);
    for (const auto& row : layout_) {
        for (const char tile : row) {
            const auto index = shareTiles.find(tile);
            if (index == std::string_view::npos) return {};
            code.push_back(static_cast<char>('0' + index));
        }
    }
    return code;
}

bool LevelEditor::importShareCode(std::string_view code) {
    constexpr std::string_view whitespace = " \t\r\n";
    const auto start = code.find_first_not_of(whitespace);
    if (start == std::string_view::npos) return false;
    code = code.substr(start, code.find_last_not_of(whitespace) - start + 1);
    if (code.size() != sharePrefix.size() + columns * rows || code.substr(0, sharePrefix.size()) != sharePrefix) {
        return false;
    }
    code.remove_prefix(sharePrefix.size());

    LevelLayout imported{};
    for (auto& row : imported) {
        for (char& tile : row) {
            const char digit = code.front();
            if (digit < '0' || digit > '9') return false;
            tile = shareTiles[static_cast<std::size_t>(digit - '0')];
            code.remove_prefix(1);
        }
    }
    if (validateLayout(imported) != LayoutIssue::None) return false;
    endStroke();
    changeLayout(imported);
    return true;
}

LevelEditor LevelEditor::load(const fs::path& path) {
    LevelEditor editor;
    std::ifstream input(path, std::ios::binary);
    LevelLayout draft{};
    std::string line;
    for (auto& row : draft) {
        if (!std::getline(input, line)) return editor;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() != row.size() || !std::all_of(line.begin(), line.end(), isLayoutTile)) return editor;
        std::copy(line.begin(), line.end(), row.begin());
    }
    if (input.peek() == std::char_traits<char>::eof() && !input.bad()) editor.layout_ = draft;
    return editor;
}

bool LevelEditor::save(const fs::path& path) const {
    if (path.filename().empty()) return false;

    const auto parent = path.parent_path();
    std::error_code error;
    if (!parent.empty()) {
        fs::create_directories(parent, error);
        if (error) return false;
    }

    // Reserve a unique temporary location beside the draft so the final rename is atomic.
    const auto directory = createDraftDirectory(parent);
    if (directory.empty()) return false;
    const auto temporary = directory / path.filename();
    std::ofstream output(temporary, std::ios::binary);
    for (const auto& row : layout_) {
        output.write(row.data(), row.size());
        output.put('\n');
    }
    output.close();

    bool saved = false;
    if (output) {
        fs::rename(temporary, path, error);
        saved = !error;
    }
    fs::remove(temporary, error);
    fs::remove(directory, error);
    return saved;
}

fs::path defaultEditorPath() {
    return defaultProgressPath().parent_path() / "custom-level.txt";
}

}  // namespace relay
