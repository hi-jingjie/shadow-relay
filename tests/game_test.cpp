#include "game.hpp"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {

using namespace relay;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void play(Game& game, std::string_view moves) {
    for (const char move : moves) {
        switch (move) {
            case 'U': game.step(Move::Up); break;
            case 'D': game.step(Move::Down); break;
            case 'L': game.step(Move::Left); break;
            case 'R': game.step(Move::Right); break;
            case '.': game.step(Move::Wait); break;
            default: std::abort();
        }
    }
}

}  // namespace

int main() {
    Game game;
    expect(!game.beginReplay(), "Replaying an empty recording should keep the first round active");
    play(game, "RRR.");
    expect(game.player() == Position{4, 4} && game.recordedTurns() == 4,
           "A blocked move and a wait must still occupy one turn each");
    expect(game.beginReplay() && game.player() == Position{2, 4},
           "Replaying should reset both characters to the starting tile");
    play(game, "....");
    expect(game.shadow() == Position{4, 4} && game.player() == Position{2, 4},
           "Waiting must advance the shadow without moving the player");
    play(game, "RRUURRRRRRDD");
    expect(game.phase() == Phase::Cleared, "The tutorial route should reach the first exit");
    game.advance();
    expect(game.levelIndex() == 1 && game.recordedTurns() == 0 && game.phase() == Phase::Recording,
           "The next level must start with an empty trace");

    play(game, "RRRRR");
    expect(game.player() == Position{6, 4}, "A closed gate must block the player's movement");
    game.restart();
    play(game, "RRUU");
    expect(!game.canUndo() && !game.undo() && game.recordedTurns() == 4,
           "Undo must leave the recorded route alone before replay begins");
    expect(game.beginReplay(), "A recorded route should be playable");
    expect(!game.canUndo() && !game.undo(), "There is nothing to undo at replay turn zero");
    play(game, "RRRR");
    expect(game.gateOpen('A') && game.canUndo(),
           "The first turn on plate A should open the gate and allow undo");
    expect(game.undo() && game.player() == Position{5, 4} && game.shadow() == Position{4, 3} &&
               game.replayTurn() == 3 && !game.gateOpen('A') && game.recordedTurns() == 4,
           "Undo should restore both positions, close the gate and rewind the replay counter");
    play(game, "U");  // The player bumps a wall, but the shadow advances to plate A.
    expect(game.player() == Position{5, 4} && game.gateOpen('A') && game.replayTurn() == 4,
           "A different action after undo must still play the same next shadow step");
    expect(game.undo() && game.player() == Position{5, 4} && !game.gateOpen('A'),
           "Undo should rewind a blocked move even when the player did not move");

    play(game, "RR");
    expect(game.tileAt(game.player()) == 'A' && game.replayTurn() == 5,
           "The route should reach gate A after the shadow finishes moving");
    expect(game.undo() && game.player() == Position{6, 4} && game.shadow() == Position{4, 2} &&
               game.replayTurn() == 4 && game.gateOpen('A'),
           "Undo after crossing the gate must keep the shadow on its last recorded plate");
    expect(game.undo() && game.undo() && game.undo() && game.undo() &&
               game.player() == Position{2, 4} && game.shadow() == Position{2, 4} &&
               game.replayTurn() == 0 && !game.canUndo() && !game.undo(),
           "Repeated undo should stop with both characters at the replay starting point");

    play(game, "RRRRRRRR");
    expect(game.phase() == Phase::Cleared && game.gateOpen('A'),
           "The shadow must hold the plate after its final recorded turn");
    expect(game.undo() && game.phase() == Phase::Replaying && game.player() == Position{9, 4} &&
               game.replayTurn() == 7 && game.gateOpen('A'),
           "Undo before advancing must restore the turn before reaching the exit");
    play(game, "R");
    game.advance();
    expect(!game.canUndo() && !game.undo() && game.replayTurn() == 0,
           "Advancing must discard the previous level's undo history");

    play(game, "UURRR");
    game.beginReplay();
    play(game, "RRR");
    expect(game.levelIndex() == 2 && game.player() == Position{4, 5} && !game.gateOpen('A'),
           "A shadow leaving plate A on turn three must close the gate before the player moves");
    expect(game.undo() && game.gateOpen('A') && game.shadow() == Position{2, 3},
           "Undo must reopen the gate if the shadow has just stepped off its plate");
    game.restart();
    expect(!game.canUndo() && !game.undo() && game.replayTurn() == 0,
           "Restarting must clear the undo history");
    play(game, "UU.RRR");
    game.beginReplay();
    play(game, "RRRRRRRR");
    expect(game.phase() == Phase::Cleared,
           "The timed route must cross A and B on the turns that the shadow holds their plates");
    game.advance();
    expect(game.phase() == Phase::Finished, "The last cleared level must show completion");
    game.advance();
    expect(game.levelIndex() == 0 && game.phase() == Phase::Recording,
           "Playing again after winning must restart from level one");

    std::cout << "All three level routes, replay timing, undo, and restart passed.\n";
}
