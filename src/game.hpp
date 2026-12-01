#pragma once

#include <cstddef>
#include <vector>

namespace relay {

inline constexpr int columns = 13;
inline constexpr int rows = 9;
inline constexpr std::size_t levelCount = 3;
inline constexpr std::size_t recordingLimit = 16;

enum class Move { Up, Down, Left, Right, Wait };
enum class Phase { Recording, Replaying, Cleared, Finished };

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
    bool canUndo() const;
    bool undo();
    void restart();
    void advance();

    char tileAt(Position position) const;
    bool gateOpen(char gate) const;
    std::size_t levelIndex() const { return levelIndex_; }
    std::size_t recordedTurns() const { return recording_.size(); }
    std::size_t replayTurn() const { return replayHistory_.size(); }
    const std::vector<Position>& recording() const { return recording_; }
    Phase phase() const { return phase_; }
    Position player() const { return player_; }
    Position shadow() const;

private:
    std::size_t levelIndex_ = 0;
    Phase phase_ = Phase::Recording;
    Position start_{};
    Position player_{};
    std::vector<Position> recording_;
    std::vector<Position> replayHistory_;
};

}  // namespace relay
