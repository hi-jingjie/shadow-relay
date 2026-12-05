#include "editor.hpp"

#include "progress.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>

namespace relay {
namespace {

namespace fs = std::filesystem;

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

}  // namespace

LevelEditor::LevelEditor() {
    reset();
}

bool LevelEditor::paint(Position tile, char value) {
    if (tile.x < 0 || tile.x >= columns || tile.y < 0 || tile.y >= rows || !isLayoutTile(value)) {
        return false;
    }
    if (value == 'S' || value == 'E') {
        for (auto& row : layout_) std::replace(row.begin(), row.end(), value, '.');
    }
    layout_[tile.y][tile.x] = value;
    return true;
}

void LevelEditor::reset() {
    for (auto& row : layout_) {
        row.fill('.');
        row.front() = '#';
        row.back() = '#';
    }
    layout_.front().fill('#');
    layout_.back().fill('#');
    layout_[2][2] = 'S';
    layout_[rows - 3][columns - 3] = 'E';
}

LayoutIssue LevelEditor::issue() const {
    return validateLayout(layout_);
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
