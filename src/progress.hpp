#pragma once

#include "game.hpp"

#include <array>
#include <filesystem>
#include <optional>

namespace relay {

struct Score {
    std::size_t recorded;
    std::size_t replayed;

    std::size_t total() const { return recorded + replayed; }
};

class Progress {
public:
    const std::optional<Score>& best(std::size_t level) const;
    bool unlocked(std::size_t level) const;
    bool recordClear(std::size_t level, Score score);

    static Progress load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path) const;

private:
    std::array<std::optional<Score>, levelCount> bestScores_{};
};

std::filesystem::path defaultProgressPath();

}  // namespace relay
