#include "game.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace relay {
namespace {

using Map = std::array<std::string_view, rows>;
constexpr char delayedGate = 'C';
constexpr int delayedGateDuration = 2;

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
    {{
        "#############",
        "#############",
        "#############",
        "##c.a########",
        "##.##########",
        "##S..C..A.E##",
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

char plateForGate(char gate) {
    switch (gate) {
        case 'A': return 'a';
        case 'B': return 'b';
        case delayedGate: return 'c';
        default: return '\0';
    }
}

Position tracePosition(const std::vector<Position>& trace, std::size_t turn, Position start) {
    const auto played = std::min(turn, trace.size());
    return played == 0 ? start : trace[played - 1];
}

}  // namespace

bool isLayoutTile(char value) {
    return std::string_view("#.SEaAbBcC").find(value) != std::string_view::npos;
}

LayoutIssue validateLayout(const LevelLayout& layout) {
    int starts = 0;
    int exits = 0;
    std::array<bool, 3> plates{};
    std::array<bool, 3> gates{};
    for (const auto& row : layout) {
        for (char tile : row) {
            if (!isLayoutTile(tile)) return LayoutIssue::InvalidTile;
            switch (tile) {
                case 'S': ++starts; break;
                case 'E': ++exits; break;
                case 'a': case 'b': case 'c': plates[tile - 'a'] = true; break;
                case 'A': case 'B': case 'C': gates[tile - 'A'] = true; break;
                default: break;
            }
        }
    }
    if (starts != 1) return LayoutIssue::StartCount;
    if (exits != 1) return LayoutIssue::ExitCount;
    if (plates != gates) return LayoutIssue::GatePair;
    return LayoutIssue::None;
}

Game::Game() {
    restart();
}

char Game::tileAt(Position position) const {
    if (position.x < 0 || position.x >= columns || position.y < 0 || position.y >= rows) {
        return '#';
    }
    if (customLayout_) return (*customLayout_)[position.y][position.x];
    return maps[levelIndex_][position.y][position.x];
}

bool Game::gateOpen(char gate) const {
    if (gate == 'B' && doubleShadowLevel()) return platePressed('A') && platePressed('B');
    return (gate == delayedGate && delayedGateTurns_ > 0) || platePressed(gate);
}

bool Game::platePressed(char gate) const {
    const char plate = plateForGate(gate);
    return plate != '\0' &&
           (tileAt(player_) == plate || (phase_ != Phase::Recording && tileAt(shadow()) == plate) ||
            (showingFirstShadow() && tileAt(firstShadow()) == plate));
}

Position Game::shadow() const {
    return tracePosition(recording_, replayTurn(), start_);
}

std::optional<Position> Game::nextShadow() const {
    const auto turn = replayTurn();
    if (phase_ != Phase::Replaying || turn >= recording_.size()) return std::nullopt;
    return recording_[turn];
}

Position Game::firstShadow() const {
    return tracePosition(firstRecording_, turnHistory_.size(), start_);
}

std::optional<Position> Game::nextFirstShadow() const {
    const auto turn = turnHistory_.size();
    if (phase_ == Phase::Cleared || phase_ == Phase::Finished || turn >= firstRecording_.size()) return std::nullopt;
    return firstRecording_[turn];
}

void Game::step(Move move) {
    if (phase_ == Phase::Cleared || phase_ == Phase::Finished) return;
    const bool recording = phase_ == Phase::Recording;
    if (recording && recording_.size() == recordingLimit) return;

    const bool delayedPlateWasPressed = platePressed(delayedGate);

    // Counting the turn advances any visible shadows before the player checks the gate.
    turnHistory_.push_back({player_, delayedGateTurns_});

    // The turn that releases plate C uses the first turn of its delay.
    if (delayedPlateWasPressed) delayedGateTurns_ = delayedGateDuration;

    const Position next = offset(player_, move);
    const char tile = tileAt(next);
    const bool blocked = tile == '#' || (plateForGate(tile) != '\0' && !gateOpen(tile));
    if (!blocked) player_ = next;

    if (platePressed(delayedGate)) {
        delayedGateTurns_ = 0;
    } else if (delayedGateTurns_ > 0) {
        --delayedGateTurns_;
    }

    if (recording) {
        // Save where the player ended up, including failed moves and waits.
        recording_.push_back(player_);
    } else if (tileAt(player_) == 'E') {
        phase_ = Phase::Cleared;
    }
}

bool Game::beginReplay() {
    if (phase_ != Phase::Recording || recording_.empty()) return false;
    if (doubleShadowLevel() && !recordingSecondShadow()) {
        firstRecording_.swap(recording_);
        resetTurns();
    } else {
        startReplay();
    }
    return true;
}

bool Game::retryReplay() {
    if (phase_ == Phase::Recording || !canUndo()) return false;
    startReplay();
    ++replayRetries_;
    return true;
}

void Game::startReplay() {
    resetTurns();
    phase_ = Phase::Replaying;
}

void Game::resetTurns() {
    player_ = start_;
    turnHistory_.clear();
    delayedGateTurns_ = 0;
}

bool Game::canUndo() const {
    return phase_ != Phase::Finished && !turnHistory_.empty();
}

bool Game::undo() {
    if (!canUndo()) return false;
    const auto previous = turnHistory_.back();
    player_ = previous.player;
    delayedGateTurns_ = previous.delayedGateTurns;
    turnHistory_.pop_back();
    if (phase_ == Phase::Recording) {
        recording_.pop_back();
    } else {
        phase_ = Phase::Replaying;
    }
    return true;
}

void Game::restart() {
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            if (tileAt({x, y}) == 'S') start_ = {x, y};
        }
    }
    firstRecording_.clear();
    recording_.clear();
    replayRetries_ = 0;
    resetTurns();
    phase_ = Phase::Recording;
}

bool Game::selectLevel(std::size_t level) {
    if (level >= levelCount) return false;
    levelIndex_ = level;
    customLayout_.reset();
    restart();
    return true;
}

bool Game::playCustomLevel(const LevelLayout& layout) {
    if (validateLayout(layout) != LayoutIssue::None) return false;
    customLayout_ = layout;
    restart();
    return true;
}

void Game::advance() {
    if (isCustomLevel()) return;
    if (phase_ == Phase::Finished) {
        selectLevel(0);
    } else if (phase_ == Phase::Cleared) {
        if (!selectLevel(levelIndex_ + 1)) phase_ = Phase::Finished;
    }
}

}  // namespace relay
