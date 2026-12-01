#include "game.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace relay {
namespace {

using Map = std::array<std::string_view, rows>;

constexpr std::array<Map, levelCount> maps{{
    {{
        "#############",
        "#...........#",
        "#...........#",
        "#....###....#",
        "#.S..###..E.#",
        "#....###....#",
        "#...........#",
        "#...........#",
        "#############",
    }},
    {{
        "#############",
        "#############",
        "####a########",
        "####.########",
        "##S....A..E##",
        "#############",
        "#############",
        "#############",
        "#############",
    }},
    {{
        "#############",
        "#############",
        "#############",
        "##a..b#######",
        "##.##########",
        "##S..A..B.E##",
        "#############",
        "#############",
        "#############",
    }},
}};

static_assert([] {
    for (const auto& map : maps) {
        int starts = 0;
        int exits = 0;
        for (const auto row : map) {
            if (row.size() != columns) return false;
            for (const char tile : row) {
                if (tile == 'S') ++starts;
                if (tile == 'E') ++exits;
            }
        }
        if (starts != 1 || exits != 1) return false;
    }
    return true;
}(), "Each map needs fixed-width rows, one start, and one exit");

Position offset(Position position, Move move) {
    switch (move) {
        case Move::Up: --position.y; break;
        case Move::Down: ++position.y; break;
        case Move::Left: --position.x; break;
        case Move::Right: ++position.x; break;
        case Move::Wait: break;
    }
    return position;
}

}  // namespace

Game::Game() {
    restart();
}

char Game::tileAt(Position position) const {
    if (position.x < 0 || position.x >= columns || position.y < 0 || position.y >= rows) {
        return '#';
    }
    return maps[levelIndex_][position.y][position.x];
}

bool Game::gateOpen(char gate) const {
    if (gate != 'A' && gate != 'B') return false;
    const char plate = gate == 'A' ? 'a' : 'b';
    return tileAt(player_) == plate || (phase_ != Phase::Recording && tileAt(shadow()) == plate);
}

Position Game::shadow() const {
    const auto played = std::min(replayTurn(), recordedTurns());
    return played == 0 ? start_ : recording_[played - 1];
}

void Game::step(Move move) {
    if (phase_ == Phase::Cleared || phase_ == Phase::Finished) return;
    const bool recording = phase_ == Phase::Recording;
    if (recording && recording_.size() == recordingLimit) return;

    // Counting the turn advances the shadow before the player checks the gate.
    if (!recording) replayHistory_.push_back(player_);

    const Position next = offset(player_, move);
    const char tile = tileAt(next);
    const bool blocked = tile == '#' || ((tile == 'A' || tile == 'B') && !gateOpen(tile));
    if (!blocked) player_ = next;

    if (recording) {
        // Save where the player ended up, including failed moves and waits.
        recording_.push_back(player_);
    } else if (tileAt(player_) == 'E') {
        phase_ = Phase::Cleared;
    }
}

bool Game::beginReplay() {
    if (phase_ != Phase::Recording || recording_.empty()) return false;
    player_ = start_;
    phase_ = Phase::Replaying;
    return true;
}

bool Game::canUndo() const {
    return !replayHistory_.empty() && (phase_ == Phase::Replaying || phase_ == Phase::Cleared);
}

bool Game::undo() {
    if (!canUndo()) return false;
    player_ = replayHistory_.back();
    replayHistory_.pop_back();
    phase_ = Phase::Replaying;
    return true;
}

void Game::restart() {
    const auto& map = maps[levelIndex_];
    for (int y = 0; y < rows; ++y) {
        const auto x = map[y].find('S');
        if (x != std::string_view::npos) {
            start_ = Position{static_cast<int>(x), y};
            break;
        }
    }
    player_ = start_;
    recording_.clear();
    replayHistory_.clear();
    phase_ = Phase::Recording;
}

void Game::advance() {
    if (phase_ == Phase::Finished) {
        levelIndex_ = 0;
        restart();
    } else if (phase_ == Phase::Cleared) {
        if (levelIndex_ + 1 == levelCount) {
            phase_ = Phase::Finished;
        } else {
            ++levelIndex_;
            restart();
        }
    }
}

}  // namespace relay
