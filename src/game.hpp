#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace relay {

inline constexpr int columns = 13;
inline constexpr int rows = 9;
inline constexpr std::size_t levelCount = 5;
inline constexpr std::size_t doubleShadowLevelIndex = 4;
inline constexpr std::size_t recordingLimit = 16;

enum class Move { Up, Down, Left, Right, Wait };
enum class Phase { Recording, Replaying, Cleared, Finished };
using LevelLayout = std::array<std::array<char, columns>, rows>;
enum class LayoutIssue { None, InvalidTile, StartCount, ExitCount, GatePair };

bool isLayoutTile(char value);
LayoutIssue validateLayout(const LevelLayout& layout);

struct Position {
    int x;
    int y;
};

inline bool operator==(Position a, Position b) {
    return a.x == b.x && a.y == b.y;
}

class Game {
public:
    Game();

    void step(Move move);
    bool beginReplay();
    bool retryReplay();
    bool canUndo() const;
    bool undo();
    void restart();
    void advance();
    bool selectLevel(std::size_t level);
    bool playCustomLevel(const LevelLayout& layout);

    char tileAt(Position position) const;
    bool gateOpen(char gate) const;
    bool platePressed(char gate) const;
    // Future turns for which the unpressed C gate remains passable.
    int delayedGateTurns() const { return delayedGateTurns_; }
    std::size_t levelIndex() const { return levelIndex_; }
    bool isCustomLevel() const { return customLayout_.has_value(); }
    bool doubleShadowLevel() const { return !isCustomLevel() && levelIndex_ == doubleShadowLevelIndex; }
    bool showingFirstShadow() const { return !firstRecording_.empty(); }
    bool recordingSecondShadow() const { return phase_ == Phase::Recording && showingFirstShadow(); }
    std::size_t recordedTurns() const { return recording_.size(); }
    std::size_t totalRecordedTurns() const { return firstRecording_.size() + recording_.size(); }
    std::size_t replayTurn() const { return phase_ == Phase::Recording ? 0 : turnHistory_.size(); }
    std::size_t replayRetries() const { return replayRetries_; }
    const std::vector<Position>& firstRecording() const { return firstRecording_; }
    const std::vector<Position>& recording() const { return recording_; }
    Phase phase() const { return phase_; }
    Position player() const { return player_; }
    Position shadow() const;
    std::optional<Position> nextShadow() const;
    Position firstShadow() const;
    std::optional<Position> nextFirstShadow() const;

private:
    struct TurnSnapshot {
        Position player;
        int delayedGateTurns;
    };

    void startReplay();
    void resetTurns();

    std::size_t levelIndex_ = 0;
    Phase phase_ = Phase::Recording;
    std::optional<LevelLayout> customLayout_;
    Position start_{};
    Position player_{};
    std::vector<Position> firstRecording_;
    std::vector<Position> recording_;
    std::vector<TurnSnapshot> turnHistory_;
    std::size_t replayRetries_ = 0;
    int delayedGateTurns_ = 0;
};

}  // namespace relay
