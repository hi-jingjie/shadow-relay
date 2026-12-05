#include "game.hpp"

#include <algorithm>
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

void testDoubleShadow(Game& game) {
    expect(game.levelIndex() == doubleShadowLevelIndex && game.doubleShadowLevel() &&
               game.phase() == Phase::Recording && !game.canUndo() && !game.showingFirstShadow() &&
               !game.recordingSecondShadow() && game.totalRecordedTurns() == 0,
           "Clearing level four must start the first recording of level five");
    play(game, "UU.");
    expect(game.undo() && game.recordedTurns() == 2 && game.player() == Position{2, 3},
           "Undo must remove a wait from the first route");
    expect(game.beginReplay() && game.phase() == Phase::Recording && game.recordingSecondShadow() &&
               game.showingFirstShadow() && game.firstShadow() == Position{2, 5} &&
               game.nextFirstShadow() == Position{2, 4} && !game.nextShadow() &&
               game.firstRecording().size() == 2 && game.recording().empty() &&
               game.totalRecordedTurns() == 2 && !game.canUndo() && !game.undo() &&
               !game.beginReplay() && !game.retryReplay(),
           "Committing the first route must start a fresh recording and expose the first shadow's preview");
    play(game, ".");
    expect(game.firstShadow() == Position{2, 4} && game.nextFirstShadow() == Position{2, 3} &&
               game.totalRecordedTurns() == 3 && game.replayTurn() == 0,
           "Each action in the second recording must advance the first shadow");
    expect(game.undo() && game.firstShadow() == Position{2, 5} && game.nextFirstShadow() == Position{2, 4} &&
               game.firstRecording().size() == 2 && game.recording().empty() && !game.undo(),
           "Second recording undo must rewind the first shadow and stop at the start of the round");
    play(game, "UURRR");
    expect(game.firstShadow() == Position{2, 3} && !game.nextFirstShadow() && game.player() == Position{5, 3} &&
               game.gateOpen('A') && game.gateOpen('B') && game.totalRecordedTurns() == 7,
           "A finished first shadow must stay on A while the second route ends on B");
    expect(game.beginReplay() && game.phase() == Phase::Replaying && !game.recordingSecondShadow() &&
               game.showingFirstShadow() && game.firstShadow() == Position{2, 5} &&
               game.shadow() == Position{2, 5} && game.nextFirstShadow() == Position{2, 4} &&
               game.nextShadow() == Position{2, 4} && !game.canUndo() && !game.undo() && !game.retryReplay(),
           "Final replay must reset the player and both shadows with new undo history");
    play(game, "RR");
    expect(game.gateOpen('A') && !game.gateOpen('B') && game.firstShadow() == Position{2, 3} &&
               game.shadow() == Position{2, 3}, "Both ghosts must advance and A alone must open only its own gate");
    expect(game.undo() && game.player() == Position{3, 5} && game.firstShadow() == Position{2, 4} &&
               game.shadow() == Position{2, 4} && game.nextFirstShadow() == Position{2, 3} && !game.gateOpen('A'),
           "Final replay undo must restore both ghosts before they press A");
    expect(game.retryReplay() && game.replayRetries() == 1 && game.replayTurn() == 0 &&
               game.player() == Position{2, 5} && game.firstShadow() == Position{2, 5} &&
               game.shadow() == Position{2, 5} && game.totalRecordedTurns() == 7 && !game.canUndo(),
           "Retry must reset both ghosts, preserve the traces, and count the retry");
    play(game, "R");
    expect(game.undo() && game.replayRetries() == 1 && !game.retryReplay(),
           "Undo must preserve the retry count and retry must skip a fresh replay");
    play(game, "RRRRRRRR");
    expect(game.phase() == Phase::Cleared && game.replayTurn() == 8 && game.gateOpen('B') &&
               !game.nextFirstShadow() && !game.nextShadow(), "Both shadows must hold their plates to clear level five");
    expect(game.undo() && game.phase() == Phase::Replaying && game.firstShadow() == Position{2, 3} &&
               game.shadow() == Position{5, 3}, "Undoing completion must leave the exhausted traces on their two plates");
    play(game, "R");
    expect(game.retryReplay() && game.replayRetries() == 2 && game.firstShadow() == Position{2, 5} &&
               game.shadow() == Position{2, 5} && game.totalRecordedTurns() == 7,
           "Retrying after completion must preserve both recorded routes and reset both shadows");
    play(game, "RRRRRRRR");
}

void testDoubleShadowLimits() {
    Game game;
    expect(game.selectLevel(doubleShadowLevelIndex), "Level five must be selectable");
    play(game, "U");
    for (std::size_t turn = 1; turn < recordingLimit; ++turn) game.step(Move::Wait);
    play(game, "U");
    expect(game.player() == Position{2, 4} && game.recordedTurns() == recordingLimit && game.beginReplay(),
           "The first recording must cap its trace as in the other levels");
    play(game, "UURRR");
    expect(game.platePressed('B') && !game.platePressed('A') && !game.gateOpen('B'),
           "In level five the B plate must be insufficient by itself");
    for (std::size_t turn = 5; turn < recordingLimit; ++turn) game.step(Move::Wait);
    play(game, "L");
    expect(game.player() == Position{5, 3} && game.totalRecordedTurns() == 2 * recordingLimit &&
               game.undo() && game.totalRecordedTurns() == 2 * recordingLimit - 1,
           "The second recording must have its own limit and undo must free a slot");
    game.restart();
    expect(!game.showingFirstShadow() && !game.recordingSecondShadow() && game.totalRecordedTurns() == 0 &&
               game.firstRecording().empty() && game.replayRetries() == 0 && !game.canUndo(),
           "Restart must return to the first recording and clear both traces");
}

void testDoubleShadowGateTiming() {
    Game game;
    game.selectLevel(doubleShadowLevelIndex);
    play(game, "UU...R");
    game.beginReplay();
    play(game, "UU.RRR");
    game.beginReplay();
    play(game, "RRRRR");
    expect(game.player() == Position{7, 5} && game.platePressed('A') && !game.platePressed('B'),
           "The player must cross A and reach the tile immediately before B");
    play(game, "R");
    expect(game.player() == Position{7, 5} && !game.platePressed('A') && game.platePressed('B') && !game.gateOpen('B'),
           "If the first shadow releases A as the second reaches B, the player must be blocked");
}

void testCustomLayout() {
    LevelLayout map;
    for (auto& row : map) row.fill('#');
    const std::string_view plates = "##c..b#######";
    const std::string_view hallway = "##S..C..B.E##";
    std::copy(plates.begin(), plates.end(), map[3].begin());
    map[4][2] = '.';
    std::copy(hallway.begin(), hallway.end(), map[5].begin());
    expect(validateLayout(map) == LayoutIssue::None, "Custom levels may use paired gates C and B without A");
    auto invalid = map;
    invalid[0][0] = 'x';
    expect(validateLayout(invalid) == LayoutIssue::InvalidTile, "Custom levels must reject unrecognized tiles");
    invalid = map;
    invalid[5][2] = '.';
    expect(validateLayout(invalid) == LayoutIssue::StartCount, "Custom levels must require a start");
    invalid = map;
    invalid[0][0] = 'E';
    expect(validateLayout(invalid) == LayoutIssue::ExitCount, "Custom levels must reject a second exit");
    invalid = map;
    invalid[3][2] = '.';
    expect(validateLayout(invalid) == LayoutIssue::GatePair, "Custom levels must reject a gate without its plate");
    invalid = map;
    invalid[5][8] = '.';
    expect(validateLayout(invalid) == LayoutIssue::GatePair, "Custom levels must reject a plate without its gate");

    Game game;
    game.selectLevel(doubleShadowLevelIndex);
    expect(game.playCustomLevel(map) && game.isCustomLevel() && !game.doubleShadowLevel() &&
               game.player() == Position{2, 5} && game.tileAt(Position{5, 5}) == 'C',
           "Playing a custom map over level five must use its own tiles and single-shadow rules");
    play(game, "UURRR");
    expect(game.gateOpen('B') && !game.playCustomLevel(invalid) && game.recordedTurns() == 5 &&
               game.player() == Position{5, 3}, "An invalid layout must leave the active custom run intact");
    expect(game.beginReplay() && game.phase() == Phase::Replaying && !game.showingFirstShadow(),
           "One recording must begin replay on a custom layout");
    play(game, "RRR");
    expect(game.tileAt(game.player()) == 'C' && game.delayedGateTurns() == 1 && game.undo() &&
               game.platePressed('C'), "A custom C gate must use the normal delay and replay undo");
    play(game, "R");
    expect(game.retryReplay() && game.replayRetries() == 1 && game.recordedTurns() == 5,
           "Retry must also preserve custom traces");
    play(game, "RRRRRRRR");
    expect(game.phase() == Phase::Cleared, "A custom B gate must open for its own plate");
    game.advance();
    expect(game.isCustomLevel() && game.phase() == Phase::Cleared, "Custom completion must stay out of the campaign");
    game.restart();
    expect(game.isCustomLevel() && game.phase() == Phase::Recording && game.recordedTurns() == 0 &&
               game.replayRetries() == 0 && game.tileAt(Position{5, 5}) == 'C',
           "Restart must keep the custom layout and clear the run");
    expect(game.selectLevel(doubleShadowLevelIndex) && !game.isCustomLevel() && game.doubleShadowLevel() &&
               game.tileAt(Position{5, 5}) == 'A', "Selecting a campaign level must leave custom play");
}

}  // namespace

int main() {
    Game game;
    expect(!game.beginReplay(), "Replaying an empty recording should keep the first round active");
    expect(!game.retryReplay(), "Retry must leave recording mode alone");
    play(game, "RRR.");
    expect(game.player() == Position{4, 4} && game.recordedTurns() == 4,
           "A blocked move and a wait must still occupy one turn each");
    const auto trace = game.recording();
    expect(!game.nextShadow(), "The next shadow step must be hidden while recording");
    expect(game.beginReplay() && game.player() == Position{2, 4},
           "Replaying should reset both characters to the starting tile");
    expect(!game.retryReplay(), "Retry must leave replay turn zero alone");
    expect(game.nextShadow() == Position{3, 4}, "Replay must show the first recorded step before it happens");
    play(game, "...");
    expect(game.nextShadow() == game.shadow() && game.player() == Position{2, 4},
           "A recorded wait must preview the shadow's current tile");
    play(game, ".");
    expect(game.shadow() == Position{4, 4} && !game.nextShadow(),
           "The shadow must stay on its final tile and hide the preview once the trace ends");
    play(game, "R");
    expect(game.retryReplay() && game.phase() == Phase::Replaying && game.replayTurn() == 0 &&
               game.player() == Position{2, 4} && game.shadow() == Position{2, 4} &&
               game.recording() == trace && !game.canUndo(),
           "Retry must return both characters to the start and keep the original recording");
    play(game, "RRUURRRRRRDD");
    expect(game.phase() == Phase::Cleared, "The tutorial route should reach the first exit");
    expect(game.retryReplay() && game.phase() == Phase::Replaying && game.recording() == trace &&
               game.player() == Position{2, 4} && game.replayTurn() == 0,
           "Retry must work after clearing a level before advancing");
    play(game, "RRUURRRRRRDD");
    game.advance();
    expect(game.levelIndex() == 1 && game.recordedTurns() == 0 && game.phase() == Phase::Recording,
           "The next level must start with an empty trace");

    play(game, "RRRRR");
    expect(game.player() == Position{6, 4}, "A closed gate must block the player's movement");
    game.restart();
    play(game, "RRUU");
    expect(game.canUndo() && game.undo() && game.player() == Position{4, 3} && game.recordedTurns() == 3,
           "Recording undo must restore the player and remove the last recorded step");
    play(game, "U");
    expect(game.beginReplay(), "A recorded route should be playable");
    expect(!game.canUndo() && !game.undo(), "There is nothing to undo at replay turn zero");
    play(game, "RRRR");
    expect(game.gateOpen('A') && game.canUndo(),
           "The first turn on plate A should open the gate and allow undo");
    expect(game.undo() && game.player() == Position{5, 4} && game.shadow() == Position{4, 3} &&
               game.replayTurn() == 3 && !game.gateOpen('A') && game.recordedTurns() == 4,
           "Undo should restore both positions, close the gate and rewind the replay counter");
    expect(game.nextShadow() == Position{4, 2}, "Undo must restore the next shadow step to preview");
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
    expect(game.levelIndex() == 3 && game.phase() == Phase::Recording,
           "Clearing the third level must advance to the delayed gate puzzle");
    play(game, "UUR");
    expect(game.delayedGateTurns() == 1 && game.gateOpen('C') && !game.platePressed('C'),
           "The player releasing plate C in recording should also leave one passable turn");
    play(game, "R");
    expect(game.undo() && game.delayedGateTurns() == 1 && game.player() == Position{3, 3} &&
               game.recordedTurns() == 3,
           "Recording undo must restore an expired gate countdown and trim the trace");
    expect(game.undo() && game.platePressed('C') && game.delayedGateTurns() == 0 && game.recordedTurns() == 2,
           "Undoing a recording step off plate C must restore its occupied state");
    game.restart();
    expect(!game.gateOpen('C') && game.delayedGateTurns() == 0,
           "Restart must discard a delayed gate countdown");

    play(game, "UURR");
    expect(game.platePressed('A') && !game.gateOpen('C') && game.beginReplay(),
           "The fourth level recording should finish on plate A after passing through plate C");
    play(game, "RR");
    expect(game.platePressed('C') && game.gateOpen('C') && game.delayedGateTurns() == 0,
           "An occupied plate C must hold the gate open without a countdown");
    play(game, "R");
    expect(game.tileAt(game.player()) == 'C' && game.gateOpen('C') && !game.platePressed('C') &&
               game.delayedGateTurns() == 1,
           "C must allow entry on the turn the shadow releases the plate");
    expect(game.undo() && game.platePressed('C') && game.delayedGateTurns() == 0,
           "Undoing the release must restore the shadow on plate C and clear the countdown");
    play(game, ".R");
    expect(game.tileAt(game.player()) == 'C' && !game.gateOpen('C') && game.delayedGateTurns() == 0,
           "C must allow entry on the turn after release and close after that turn");
    expect(game.undo() && game.player() == Position{4, 5} && game.delayedGateTurns() == 1 &&
               game.gateOpen('C'),
           "Undoing the last passable turn must restore the one remaining turn");
    play(game, ".R");
    expect(game.player() == Position{4, 5} && !game.gateOpen('C'),
           "C must block attempted entry two turns after release");
    expect(game.undo() && game.undo() && game.delayedGateTurns() == 1,
           "Undo must restore the countdown even after a blocked step");
    expect(game.retryReplay() && game.delayedGateTurns() == 0 && !game.gateOpen('C') &&
               game.replayTurn() == 0 && game.recordedTurns() == 4,
           "Retry must clear the countdown while preserving the fourth level recording");
    play(game, "RRRRRRRR");
    expect(game.phase() == Phase::Cleared, "The fourth level route must cross C, then A, to reach the exit");
    game.advance();
    testDoubleShadow(game);
    game.advance();
    expect(game.phase() == Phase::Finished, "The last cleared level must show completion");
    expect(!game.retryReplay(), "Retry must leave the campaign completion screen alone");
    game.advance();
    expect(game.levelIndex() == 0 && game.phase() == Phase::Recording && game.replayRetries() == 0,
           "Playing again after winning must restart from level one");

    play(game, "R");
    expect(!game.selectLevel(levelCount) && game.levelIndex() == 0 && game.recordedTurns() == 1 &&
               game.player() == Position{3, 4},
           "Selecting an out-of-range level must leave the current run intact");
    expect(game.selectLevel(3) && game.levelIndex() == 3 && game.phase() == Phase::Recording &&
               game.player() == Position{2, 5} && game.recordedTurns() == 0,
           "Selecting a valid level must put the player at its start with an empty recording");
    play(game, "UUR");
    expect(game.delayedGateTurns() == 1 && game.beginReplay() && !game.gateOpen('C'),
           "Beginning replay must discard any countdown from recording");
    play(game, "RRR");
    expect(game.delayedGateTurns() == 1 && game.selectLevel(3) && game.phase() == Phase::Recording &&
               game.player() == Position{2, 5} && game.recordedTurns() == 0 && game.replayTurn() == 0 &&
               !game.gateOpen('C'),
           "Selecting the current level must also reset the recording, replay history, and countdown");

    testDoubleShadowLimits();
    testDoubleShadowGateTiming();
    testCustomLayout();
    std::cout << "All five campaign routes, custom play, timed gates, preview, retry, undo, restart, and selection passed.\n";
}
