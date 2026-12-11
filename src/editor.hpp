#pragma once

#include "game.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace relay {

class LevelEditor {
public:
    LevelEditor();

    const LevelLayout& layout() const { return layout_; }
    bool paint(Position tile, char value);
    void beginStroke();
    void endStroke();
    bool canUndo() const;
    bool canRedo() const;
    bool undo();
    bool redo();
    void reset();
    LayoutIssue issue() const;
    std::string shareCode() const;
    bool importShareCode(std::string_view code);

    static LevelEditor load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path) const;

private:
    void changeLayout(const LevelLayout& next);
    LevelLayout layout_{};
    std::vector<LevelLayout> undo_;
    std::vector<LevelLayout> redo_;
    bool strokeActive_ = false;
    bool strokeRecorded_ = false;
};

std::filesystem::path defaultEditorPath();

}  // namespace relay
