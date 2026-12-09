#pragma once

#include "game.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace relay {

class LevelEditor {
public:
    LevelEditor();

    const LevelLayout& layout() const { return layout_; }
    bool paint(Position tile, char value);
    void reset();
    LayoutIssue issue() const;
    std::string shareCode() const;
    bool importShareCode(std::string_view code);

    static LevelEditor load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path) const;

private:
    LevelLayout layout_{};
};

std::filesystem::path defaultEditorPath();

}  // namespace relay
