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
    expect(game.beginReplay(), "A recorded route should be playable");
    play(game, "RRRRRRRR");
    expect(game.phase() == Phase::Cleared && game.gateOpen('A'),
           "The shadow must hold the plate after its final recorded turn");
    game.advance();

    play(game, "UURRR");
    game.beginReplay();
    play(game, "RRR");
    expect(game.levelIndex() == 2 && game.player() == Position{4, 5} && !game.gateOpen('A'),
           "A shadow leaving plate A on turn three must close the gate before the player moves");
    game.restart();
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

    std::cout << "All three level routes, replay timing, and restart passed.\n";
}
