#include "editor.hpp"
#include "game.hpp"
#include "guides.hpp"
#include "progress.hpp"
#include "raylib.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#ifdef _WIN32
void disableGameInputMethod();
#endif

namespace {

using relay::Game;
using relay::Move;
using relay::Phase;
using relay::Position;

constexpr int screenWidth = 1088;
constexpr int screenHeight = 768;
constexpr int boardShift = 24;
constexpr int cellSize = 48;
constexpr int boardX = 62;
constexpr int boardY = 161 + boardShift;

constexpr Color background{13, 20, 31, 255};
constexpr Color panel{21, 30, 44, 255};
constexpr Color panelEdge{42, 55, 74, 255};
constexpr Color well{11, 18, 27, 255};
constexpr Color ink{237, 244, 248, 255};
constexpr Color mutedInk{168, 186, 203, 255};
constexpr Color disabledInk{116, 133, 150, 255};
constexpr Color mint{110, 232, 209, 255};
constexpr Color lavender{204, 185, 255, 255};
constexpr Color sky{112, 211, 255, 255};
constexpr Color green{153, 233, 139, 255};
constexpr Color gold{247, 185, 110, 255};
constexpr Color blue{149, 181, 255, 255};
constexpr Color coral{245, 149, 172, 255};

struct Text {
    const char* chinese;
    const char* english;
};

enum Label {
    Title, Levels, Recording, Replaying, Cleared, Finished, Objective, Legend,
    Player, Shadow, Exit, Plate, LockedGate, OpenGate, Controls, MoveKey,
    MoveAction, WaitAction, PlayAction, UndoAction, RetryAction, HintOn, HintOff,
    ResetAction, NextAction, AgainAction,
    Trace, Progress, ShadowStopped, NextHint, FinalHint, FinishedHint, LastAction,
    LevelOne, LevelTwo, LevelThree, LevelFour, IntroOne, IntroTwo, IntroThree, IntroFour,
    HelpOne, HelpTwo, HelpThree, HelpFour, UnlockedLevel, LockedLevel, ClearedLevel,
    Results, RunScore, BestScore, DelayHeld, DelayTurns, DelayClosed, SaveFailed,
    LevelFive, IntroFive, IntroSecond, HelpFive, RoundOne, RoundTwo, BothShadows,
    ShadowOne, ShadowTwo, CommitFirst, OpenGuide, MoreGuide, CloseGuide, GuideStep,
    TargetTurns, TargetNoRetry, TargetMet, TargetMissed, TargetBest, EditorTitle,
    EditorBack, EditorTiles, EditorPaint, EditorTileTypes, EditorPlay, EditorSave, EditorReset,
    EditorReady, EditorInvalid, EditorStart, EditorExit, EditorPair, EditorSaved, EditorSaveFailed,
    EditorCopy, EditorPaste, EditorCopied, EditorCopyBlocked, EditorCopyFailed,
    EditorImported, EditorImportFailed,
    CustomTitle, CustomIntro, CustomReplay, CustomDone, DoubleGateRule, OpenEditorAction,
    BackToEditorAction, RecordFirstMove, BeginReplayButton, NextRecordingButton,
    ShowControls, HideControls, EditorUndo, EditorRedo, EditorUndone, EditorRedone,
    RetryResult, NextResult, FinishResult, AgainResult, LabelCount
};

constexpr std::array<Text, LabelCount> labels{{
    {u8"影子接力", "SHADOW RELAY"},
    {u8"关卡 (1-5)", "LEVELS (1-5)"},
    {u8"正在录制", "RECORDING"},
    {u8"影子回放", "REPLAYING"},
    {u8"关卡通过", "LEVEL CLEARED"},
    {u8"全部通关", "ALL LEVELS CLEARED"},
    {u8"本关目标", "Objective"},
    {u8"棋盘标记", "Board markers"},
    {u8"玩家", "Player"},
    {u8"影子", "Shadow"},
    {u8"出口", "Exit"},
    {u8"踏板", "Plate"},
    {u8"关闭的门", "Closed gate"},
    {u8"开启的门", "Open gate"},
    {u8"键盘操作", "Controls"},
    {u8"WASD / 方向键", "WASD / Arrows"},
    {u8"移动", "Move"},
    {u8"原地等待", "Wait one turn"},
    {u8"开始回放", "Begin replay"},
    {u8"撤销一步", "Undo one turn"},
    {u8"重试回放", "Retry replay"},
    {u8"下步提示已开", "Shadow hint on"},
    {u8"下步提示已关", "Shadow hint off"},
    {u8"重开本关", "Restart level"},
    {u8"下一关", "Next level"},
    {u8"再玩一次", "Play again"},
    {u8"录制步数", "Recorded turns"},
    {u8"影子进度", "Shadow progress"},
    {u8"影子已停在最后一格", "Shadow holding its last tile"},
    {u8"按 Enter 进入下一关。", "Press Enter for the next level."},
    {u8"按 Enter 查看通关结果。", "Press Enter to finish."},
    {u8"按 Enter 从第一关重新开始。", "Press Enter to play from level one."},
    {u8"查看通关结果", "Finish"},
    {u8"第一次回放", "First replay"},
    {u8"留在踏板上", "Hold the plate"},
    {u8"两道门", "Two gates"},
    {u8"延时门", "Delayed gate"},
    {u8"先走几步，再按 Tab 回放。\n回到起点后，走到绿色出口。",
     "Take a few steps, then press Tab.\nFrom the start, reach the green exit."},
    {u8"走到 A 踏板后按 Tab。\n回放结束时，影子会留在踏板上。",
     "Reach plate A, then press Tab.\nYour shadow stays there after replay."},
    {u8"先踩 A，再走到 B 后按 Tab。\n在 A 上按一次空格，留出过门时间。",
     "Step on A, then reach B and press Tab.\nWait once on A to allow time to cross."},
    {u8"先踩 C，再走到 A 后按 Tab。\nC 门延时两回合（含离开时）。",
     "Step on C, then A. Press Tab.\nC delay: release turn + next turn."},
    {u8"每走一步，影子也走一步。\n绕过墙壁，走到绿色出口。",
     "Your shadow moves with each turn.\nGo around the wall to the green exit."},
    {u8"影子踩住 A 时，A 门开启。\n穿过 A 门，抵达绿色出口。",
     "Gate A opens while A is held.\nCross it and reach the green exit."},
    {u8"门开启时穿过对应的门。\n按空格可等待影子踩上踏板。",
     "Cross each gate while it is open.\nPress Space to let the shadow catch up."},
    {u8"踩住 A 才能开启 A 门。\n离开 C 后，趁余时穿过 C 门。",
     "Hold plate A to keep gate A open.\nCross gate C before its delay ends."},
    {u8"已解锁", "OPEN"},
    {u8"未解锁", "LOCKED"},
    {u8"已通关", "CLEARED"},
    {u8"本次成绩", "Run score"},
    {u8"录制 %zu / 回放 %zu / 合计 %zu", "Recorded %zu / Replayed %zu / Total %zu"},
    {u8"最佳总步数 %zu", "Best total %zu"},
    {u8"C 门开启 · 踏板已踩住", "Gate C open / plate held"},
    {u8"C 门开启 · 剩余 %d 回合", "Gate C open / %d turn left"},
    {u8"C 门关闭", "Gate C closed"},
    {u8"进度未保存", "Progress not saved"},
    {u8"双影接力", "Double shadow"},
    {u8"第一轮录制蓝色影子的路线。\n按 Tab 提交并开始第二轮。",
     "Record the blue shadow's route.\nPress Tab to start round two."},
    {u8"蓝色影子会跟随第一轮路线。\n按 Tab 提交后，两个影子会回放。",
     "The blue shadow follows round one.\nPress Tab to replay both routes."},
    {u8"让两个影子协作开启通往出口的门。", "Use both shadows to open the way out."},
    {u8"录制 · 第一轮", "RECORDING / ROUND 1"},
    {u8"录制 · 第二轮", "RECORDING / ROUND 2"},
    {u8"双影回放", "TWO SHADOWS REPLAYING"},
    {u8"影子一", "Shadow 1"},
    {u8"影子二", "Shadow 2"},
    {u8"开始第二轮", "Start round two"},
    {u8"查看解谜提示", "Puzzle hint"},
    {u8"下一条提示", "Next hint"},
    {u8"关闭解谜提示", "Close hints"},
    {u8"提示 %d / %d", "Hint %d / %d"},
    {u8"挑战 · 总步数 ≤ %zu", "Challenge / %zu turns or fewer"},
    {u8"挑战 · 总步数 ≤ %zu 且不用 T", "Challenge / %zu turns max, no T retries"},
    {u8"已达成", "Met"},
    {u8"未达成", "Missed"},
    {u8"已达成", "Best met"},
    {u8"关卡编辑器", "Level editor"},
    {u8"Esc 返回", "Esc  Back"},
    {u8"地块", "Tiles"},
    {u8"左键绘制，右键擦除", "Left click to paint, right click to erase"},
    {u8"小写是踏板，大写是门", "Lowercase plates, uppercase gates"},
    {u8"Enter  试跑", "Enter  Test level"},
    {u8"Ctrl+S  保存", "Ctrl+S  Save"},
    {u8"重置布局", "Reset layout"},
    {u8"布局可试跑", "Ready to test"},
    {u8"布局包含无效地块", "The layout has an invalid tile"},
    {u8"请放置一个起点 S", "Place exactly one start (S)"},
    {u8"请放置一个出口 E", "Place exactly one exit (E)"},
    {u8"踏板与对应的门须成对出现", "Each plate needs its matching gate"},
    {u8"地图已保存", "Level saved"},
    {u8"地图未保存", "Level could not be saved"},
    {u8"复制地图码", "Copy map code"},
    {u8"粘贴地图码", "Paste map code"},
    {u8"地图码已复制", "Map code copied"},
    {u8"请补齐布局后再复制", "Finish the layout before copying"},
    {u8"复制失败，请重试", "Copy failed. Please try again."},
    {u8"地图已导入，可试玩或保存", "Map imported. Test or save it."},
    {u8"地图码无效，草稿已保留", "Invalid code. Draft kept."},
    {u8"自制关卡试跑", "Custom level test"},
    {u8"录制路线，再按 Tab 回放。", "Record a route, then press Tab."},
    {u8"利用影子穿过门，抵达出口。", "Use the shadow to reach the exit."},
    {u8"按 Esc 返回编辑器。", "Press Esc to return to the editor."},
    {u8"B 门需要同时踩住 A 和 B。", "Gate B needs both A and B held."},
    {u8"V  关卡编辑器", "V  Level editor"},
    {u8"返回编辑器", "Back to editor"},
    {u8"用方向键或 WASD 录下第一步", "Record your first move with arrows or WASD"},
    {u8"Tab  开始回放", "Tab  Start replay"},
    {u8"Tab  录第二条路线", "Tab  Record route two"},
    {u8"F1  操作说明", "F1  Controls"},
    {u8"F1  返回棋盘", "F1  Back to game"},
    {u8"撤销 Ctrl+Z", "Undo Ctrl+Z"},
    {u8"重做 Ctrl+Y", "Redo Ctrl+Y"},
    {u8"已撤销编辑", "Edit undone"},
    {u8"已重做编辑", "Edit redone"},
    {u8"T  重试回放", "T  Retry replay"},
    {u8"Enter  下一关", "Enter  Next level"},
    {u8"Enter  查看通关结果", "Enter  Finish campaign"},
    {u8"Enter  再玩一次", "Enter  Play again"},
}};

constexpr std::array<Label, relay::levelCount> levelNames{LevelOne, LevelTwo, LevelThree, LevelFour, LevelFive};
constexpr std::array<Label, relay::levelCount> recordHints{IntroOne, IntroTwo, IntroThree, IntroFour, IntroFive};
constexpr std::array<Label, relay::levelCount> replayHints{HelpOne, HelpTwo, HelpThree, HelpFour, HelpFive};

struct InterfaceFont {
    Font font;
    bool chinese;

    const char* get(Label label) const {
        return chinese ? labels[label].chinese : labels[label].english;
    }

    void draw(const char* value, float x, float y, float size, Color color) const {
        DrawTextEx(font, value, {x, y}, size, 0.7f, color);
    }

    void draw(Label label, float x, float y, float size, Color color) const {
        draw(get(label), x, y, size, color);
    }

    float width(const char* value, float size) const {
        return MeasureTextEx(font, value, size, 0.7f).x;
    }

    void drawFitted(const char* value, float x, float y, float size, float maxWidth, Color color) const {
        const float textWidth = width(value, size);
        draw(value, x, y, textWidth > maxWidth ? size * maxWidth / textWidth : size, color);
    }

    void center(const char* value, float x, float y, float size, Color color) const {
        draw(value, x - width(value, size) / 2, y, size, color);
    }
};

InterfaceFont loadInterfaceFont() {
    const char* windows = std::getenv("WINDIR");
    if (!windows) return {GetFontDefault(), false};

    std::vector<int> codepoints;
    for (int cp = 32; cp <= 126; ++cp) codepoints.push_back(cp);
    const auto addCodepoints = [&codepoints](const char* value) {
        for (const char* next = value; *next != '\0';) {
            int bytes = 0;
            const int cp = GetCodepointNext(next, &bytes);
            if (cp > 126) codepoints.push_back(cp);
            next += bytes;
        }
    };
    for (const Text& label : labels) addCodepoints(label.chinese);
    for (std::size_t level = 0; level < relay::levelCount; ++level) {
        for (int hint = 0; hint < relay::hintCount; ++hint) {
            addCodepoints(relay::hintText(level, hint).chinese);
        }
    }
    std::sort(codepoints.begin(), codepoints.end());
    codepoints.erase(std::unique(codepoints.begin(), codepoints.end()), codepoints.end());

    // These fonts are read from Windows. Only the glyphs used by the game are loaded.
    const std::string fonts = std::string(windows) + "/Fonts/";
    for (const char* name : {"Deng.ttf", "simhei.ttf", "segoeui.ttf"}) {
        const std::string path = fonts + name;
        if (!FileExists(path.c_str())) continue;
        const bool chinese = std::string(name) != "segoeui.ttf";
        const int glyphCount = chinese ? static_cast<int>(codepoints.size()) : 95;
        Font font = LoadFontEx(path.c_str(), 48, codepoints.data(), glyphCount);
        if (!IsFontValid(font) || font.texture.id == GetFontDefault().texture.id) continue;
        const bool hasAllGlyphs = std::all_of(font.glyphs, font.glyphs + font.glyphCount,
                                              [](const GlyphInfo& glyph) { return glyph.advanceX > 0; });
        if (!hasAllGlyphs) {
            UnloadFont(font);
            continue;
        }
        SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
        return {font, chinese};
    }
    return {GetFontDefault(), false};
}

void roundedBox(Rectangle box, float roundness, Color fill, Color border) {
    DrawRectangleRounded(box, roundness, 8, fill);
    DrawRectangleRoundedLinesEx(box, roundness, 8, 1, border);
}

Vector2 cellCenter(Position position) {
    return {static_cast<float>(boardX + position.x * cellSize + cellSize / 2),
            static_cast<float>(boardY + position.y * cellSize + cellSize / 2)};
}

void drawPlayer(Vector2 at, float size) {
    DrawPoly(at, 4, size + 2, 0, well);
    DrawPoly(at, 4, size, 0, mint);
    DrawCircleV(at, size * 0.23f, well);
}

void drawShadow(Vector2 at, float size, Color color = lavender) {
    DrawPolyLinesEx(at, 6, size, 0, 4.5f, well);
    DrawPolyLinesEx(at, 6, size, 0, 2, color);
}

void drawExit(Vector2 at, float size) {
    DrawCircleV(at, size + 3, Fade(green, 0.17f));
    DrawRing(at, size - 2, size, 0, 360, 32, green);
    DrawRectangleRec({at.x - 2, at.y - size / 2, 4, size}, green);
}

Color gateAccent(char letter) {
    switch (letter) {
        case 'A': return gold;
        case 'C': return coral;
        default: return blue;
    }
}

void drawPlate(const InterfaceFont& type, Vector2 at, float size, char letter, bool pressed) {
    const Color color = gateAccent(letter);
    roundedBox({at.x - size, at.y - size, size * 2, size * 2}, 0.28f,
               Fade(color, pressed ? 0.55f : 0.12f), color);
    const char mark[]{letter, '\0'};
    type.center(mark, at.x, at.y - size * 0.58f, size * 1.16f, pressed ? well : color);
}

void drawGate(const InterfaceFont& type, Vector2 at, float size, char letter, bool open) {
    const Color accent = gateAccent(letter);
    const Color color = open ? green : accent;
    const float halfWidth = size * 0.76f;
    if (!open) {
        DrawRectangleRec({at.x - halfWidth, at.y - size, halfWidth * 2, size * 2}, Fade(color, 0.24f));
        DrawLineEx({at.x - halfWidth, at.y - size}, {at.x + halfWidth, at.y - size}, 2, color);
        DrawLineEx({at.x - halfWidth, at.y + size}, {at.x + halfWidth, at.y + size}, 2, color);
    }
    DrawLineEx({at.x - halfWidth, at.y - size}, {at.x - halfWidth, at.y + size}, 2.5f, color);
    DrawLineEx({at.x + halfWidth, at.y - size}, {at.x + halfWidth, at.y + size}, 2.5f, color);
    const char mark[]{letter, '\0'};
    type.center(mark, at.x, at.y - size * 0.56f, size * 1.12f, letter == 'C' ? accent : color);
}

void drawBoardFrame() {
    roundedBox({40, 144 + boardShift, 668, 466}, 0.065f, panel, panelEdge);
    DrawRectangle(boardX - 3, boardY - 3, relay::columns * cellSize + 6,
                  relay::rows * cellSize + 6, well);
}

void drawTile(const InterfaceFont& type, Vector2 at, char tile, bool pressed, bool open) {
    const Rectangle cell{at.x - 22, at.y - 22, 44, 44};
    if (tile == '#') {
        DrawRectangleRec(cell, {26, 37, 53, 255});
        DrawRectangleRec({cell.x + 2, cell.y + 2, 40, 2}, {38, 51, 69, 255});
        return;
    }

    DrawRectangleRec(cell, {36, 57, 73, 255});
    DrawRectangleLinesEx(cell, 1, {48, 72, 90, 255});
    switch (tile) {
        case 'S':
            DrawPolyLinesEx(at, 4, 13, 0, 1, Fade(mint, 0.55f));
            break;
        case 'E':
            drawExit(at, 13);
            break;
        case 'a': case 'b': case 'c':
            drawPlate(type, at, 17, static_cast<char>(tile - 'a' + 'A'), pressed);
            break;
        case 'A': case 'B': case 'C':
            drawGate(type, at, 16, tile, open);
            break;
        default:
            DrawCircleV(at, 1.5f, {78, 101, 118, 255});
            break;
    }
}

void drawShadowPreview(Position position, float radius, Color color) {
    const Vector2 at = cellCenter(position);
    const Rectangle hint{at.x - radius, at.y - radius, radius * 2, radius * 2};
    DrawRectangleRec(hint, Fade(color, 0.14f));
    DrawRectangleLinesEx(hint, 1.5f, Fade(color, 0.76f));
}

void drawTrace(const std::vector<Position>& trace, float offset, Color color) {
    for (const Position position : trace) {
        const Vector2 at = cellCenter(position);
        DrawCircleV({at.x + offset, at.y + 15}, 2.5f, Fade(color, 0.62f));
    }
}

struct GateFeedback {
    struct State {
        std::array<bool, 3> plate{};
        std::array<bool, 3> gate{};
    };

    static constexpr double duration = 0.46;
    std::array<double, 3> plateUntil{};
    std::array<double, 3> gateUntil{};

    static State snapshot(const Game& game) {
        State state;
        for (std::size_t index = 0; index < state.gate.size(); ++index) {
            const auto letter = static_cast<char>('A' + index);
            state.plate[index] = game.platePressed(letter);
            state.gate[index] = game.gateOpen(letter);
        }
        return state;
    }

    void observe(const State& before, const Game& after, double now) {
        for (std::size_t index = 0; index < gateUntil.size(); ++index) {
            const auto gate = static_cast<char>('A' + index);
            const bool opened = !before.gate[index] && after.gateOpen(gate);
            if (opened) gateUntil[index] = now + duration;
            if (after.platePressed(gate) && (opened || !before.plate[index])) {
                plateUntil[index] = now + duration;
            }
        }
    }
};

void drawBoard(const Game& game, const InterfaceFont& type, bool showShadowHint, const GateFeedback& feedback) {
    drawBoardFrame();
    const bool activeShadow = game.phase() != Phase::Recording;
    const bool firstShadow = game.showingFirstShadow();
    const auto playerPosition = game.player();
    const auto activeShadowPosition = game.shadow();
    const auto firstShadowPosition = game.firstShadow();
    const double now = GetTime();
    for (int y = 0; y < relay::rows; ++y) {
        for (int x = 0; x < relay::columns; ++x) {
            const Position position{x, y};
            const char tile = game.tileAt(position);
            const bool pressed = tile >= 'a' && tile <= 'c' &&
                                 (position == playerPosition ||
                                  (activeShadow && position == activeShadowPosition) ||
                                  (firstShadow && position == firstShadowPosition));
            const bool open = tile >= 'A' && tile <= 'C' && game.gateOpen(tile);
            const Vector2 at = cellCenter(position);
            drawTile(type, at, tile, pressed, open);
            const double pulse = pressed ? feedback.plateUntil[tile - 'a'] : (open ? feedback.gateUntil[tile - 'A'] : 0.0);
            if (pulse > now) {
                const float strength = static_cast<float>((pulse - now) / GateFeedback::duration);
                const Color color = pressed ? gateAccent(static_cast<char>(tile - 'a' + 'A')) : green;
                DrawRectangleLinesEx({at.x - 22, at.y - 22, 44, 44}, 3, Fade(color, strength));
            }
            if (tile == 'C' && open && game.delayedGateTurns() > 0) {
                char remaining[12];
                std::snprintf(remaining, sizeof(remaining), "%d", game.delayedGateTurns());
                DrawCircleV({at.x + 15, at.y - 15}, 9, coral);
                type.center(remaining, at.x + 15, at.y - 22, 14, well);
            }
        }
    }

    if (showShadowHint) {
        if (const auto next = game.nextFirstShadow()) drawShadowPreview(*next, 21, sky);
        if (const auto next = game.nextShadow()) {
            drawShadowPreview(*next, game.doubleShadowLevel() ? 17.5f : 21, lavender);
        }
    }

    const bool firstRecording = game.doubleShadowLevel() && !game.showingFirstShadow();
    drawTrace(game.firstRecording(), 15, sky);
    drawTrace(game.recording(), firstRecording ? 15 : -15, firstRecording ? sky : lavender);

    const bool overlapping = firstShadow && activeShadow && firstShadowPosition == activeShadowPosition;
    if (firstShadow) drawShadow(cellCenter(firstShadowPosition), overlapping ? 21 : 19, sky);
    if (activeShadow) drawShadow(cellCenter(activeShadowPosition), overlapping ? 15 : 19);
    drawPlayer(cellCenter(playerPosition), 12);
}

constexpr Rectangle levelButton(std::size_t index) {
    return {722 + static_cast<float>(index) * 66, 57, 59, 49};
}

constexpr Rectangle openEditorButton{921, 23, 126, 26};
constexpr Rectangle backButton{889, 57, 158, 49};
constexpr Rectangle phaseButton{499, 135, 199, 28};
constexpr Rectangle controlsButton{754, 650, 272, 38};
constexpr Rectangle nextResultButton{754, 329, 272, 42};
constexpr Rectangle retryResultButton{754, 383, 272, 42};

struct PlayUi {
    GateFeedback feedback;
    bool controlsOpen = false;
};

void drawButton(const InterfaceFont& type, Rectangle box, Label label, Color accent, bool active = true) {
    const Color color = active ? accent : disabledInk;
    roundedBox(box, 0.27f, active ? Fade(color, 0.10f) : well, active ? Fade(color, 0.55f) : panelEdge);
    type.center(type.get(label), box.x + box.width / 2, box.y + (box.height - 16) / 2, 16, color);
}

bool canCommitRecording(const Game& game) {
    return game.phase() == Phase::Recording && game.recordedTurns() > 0;
}

void drawPhaseStrip(const Game& game, const InterfaceFont& type) {
    Label stage = Recording;
    Color accent = mint;
    if (game.phase() == Phase::Recording && game.doubleShadowLevel()) {
        stage = game.recordingSecondShadow() ? RoundTwo : RoundOne;
        accent = game.recordingSecondShadow() ? lavender : sky;
    } else if (game.phase() == Phase::Replaying) {
        stage = game.doubleShadowLevel() ? BothShadows : Replaying;
        accent = lavender;
    } else if (game.phase() == Phase::Cleared || game.phase() == Phase::Finished) {
        stage = game.phase() == Phase::Cleared ? Cleared : Finished;
        accent = green;
    }
    roundedBox({40, 132, 668, 34}, 0.30f, panel, Fade(accent, 0.48f));
    DrawCircle(56, 149, 4, accent);
    type.draw(stage, 69, 139, 18, accent);
    if (canCommitRecording(game)) {
        const bool firstOfTwo = game.doubleShadowLevel() && !game.recordingSecondShadow();
        drawButton(type, phaseButton, firstOfTwo ? NextRecordingButton : BeginReplayButton, accent);
    } else if (game.phase() == Phase::Recording) {
        type.drawFitted(type.get(RecordFirstMove), 291, 141, 16, 400, mutedInk);
    }
}

void drawTitle(const InterfaceFont& type, Label label) {
    DrawPolyLinesEx({49, 41}, 4, 8, 0, 1.8f, mint);
    DrawPoly({49, 41}, 4, 3, 0, mint);
    type.draw(Title, 68, 30, 19, mint);
    type.draw(label, 39, 60, 46, ink);
    DrawLine(40, 122, 1048, 122, panelEdge);
}

void drawHeader(const Game& game, const InterfaceFont& type, const relay::Progress& progress,
                bool progressSaved) {
    if (game.isCustomLevel()) {
        drawTitle(type, CustomTitle);
        drawButton(type, backButton, EditorBack, mint);
        return;
    }

    drawTitle(type, levelNames[game.levelIndex()]);
    type.draw(Levels, levelButton(0).x, 32, 17, mutedInk);
    if (!progressSaved) type.draw(SaveFailed, 565, 32, 17, gold);
    drawButton(type, openEditorButton, OpenEditorAction, mint);

    for (std::size_t i = 0; i < relay::levelCount; ++i) {
        const Rectangle button = levelButton(i);
        const float center = button.x + button.width / 2;
        const bool active = i == game.levelIndex() && game.phase() != Phase::Finished;
        const bool complete = progress.best(i).has_value();
        const bool unlocked = progress.unlocked(i);
        const Color fill = complete ? Color{36, 75, 69, 255} : (unlocked ? panel : well);
        const Color border = active || complete ? Fade(mint, active ? 1.0f : 0.55f) : panelEdge;
        const Color number = active || complete ? mint : (unlocked ? ink : disabledInk);
        const Label state = complete ? ClearedLevel : (unlocked ? UnlockedLevel : LockedLevel);
        const Color stateColor = complete ? mint : (unlocked ? mutedInk : disabledInk);
        roundedBox(button, 0.25f, fill, border);
        const char level[]{static_cast<char>('1' + i), '\0'};
        type.center(level, center, 62, 22, number);
        type.center(type.get(state), center, 88, 11, stateColor);
    }

}

void drawTraceSlots(const Game& game, const InterfaceFont& type, const std::vector<Position>& trace,
                    std::size_t progress, bool recording, Color color, float y, bool twoLanes) {
    const float slotWidth = twoLanes ? 33 : 34;
    const float slotGap = 5.5f;
    const float slotHeight = twoLanes ? 16 : 24;
    for (std::size_t i = 0; i < relay::recordingLimit; ++i) {
        const float x = (twoLanes ? 81 : 58) + static_cast<float>(i) * (slotWidth + slotGap);
        const bool filled = i < trace.size();
        const bool reached = i < progress;
        const bool current = !recording && progress == i + 1;
        const Color fill = filled ? Fade(color, 0.17f) : well;
        const Color edge = reached ? color : (filled && recording ? Fade(color, 0.52f) : panelEdge);
        roundedBox({x, y, slotWidth, slotHeight}, 0.27f, current ? color : fill, edge);
        if (!filled) continue;

        const char tile = game.tileAt(trace[i]);
        const Color glyph = current ? well : color;
        if (tile >= 'a' && tile <= 'c') {
            const char plate[]{static_cast<char>(tile - 'a' + 'A'), '\0'};
            type.center(plate, x + slotWidth / 2, y + (twoLanes ? 1 : 3), twoLanes ? 12 : 16, glyph);
        } else {
            DrawCircleV({x + slotWidth / 2, y + slotHeight / 2}, 2, glyph);
        }
    }
}

void drawTimeline(const Game& game, const InterfaceFont& type) {
    roundedBox({40, 624 + boardShift, 668, 73}, 0.20f, panel, panelEdge);
    const bool recording = game.phase() == Phase::Recording;
    const bool twoLanes = game.showingFirstShadow();
    const std::size_t count = game.recordedTurns();
    const std::size_t progress = std::min(game.replayTurn(), count);
    const std::size_t firstProgress = std::min(recording ? count : game.replayTurn(), game.firstRecording().size());
    char turns[32];
    std::snprintf(turns, sizeof(turns), "%zu / %zu", recording ? count : progress,
                  recording ? relay::recordingLimit : count);
    const Label heading = recording ? Trace : Progress;
    type.draw(heading, 58, 632 + boardShift, 17, mutedInk);
    if (!twoLanes && !recording && progress == count) {
        type.draw(ShadowStopped, 72 + type.width(type.get(heading), 17), 632 + boardShift, 16, lavender);
    }
    type.draw(turns, 689 - type.width(turns, 17), 632 + boardShift, 17, ink);

    if (twoLanes) {
        type.draw("1", 59, 654 + boardShift, 13, sky);
        type.draw("2", 59, 674 + boardShift, 13, lavender);
        drawTraceSlots(game, type, game.firstRecording(), firstProgress, false, sky, 652 + boardShift, true);
        drawTraceSlots(game, type, game.recording(), progress, recording, lavender, 672 + boardShift, true);
    } else {
        const Color color = game.doubleShadowLevel() ? sky : (recording ? mint : lavender);
        drawTraceSlots(game, type, game.recording(), progress, recording, color, 659 + boardShift, false);
    }
}

void drawGuide(const Game& game, const InterfaceFont& type, int hintIndex) {
    if (hintIndex < 0 || game.isCustomLevel() || game.phase() == Phase::Finished) return;
    const relay::HintText hint = relay::hintText(game.levelIndex(), hintIndex);
    roundedBox({40, 703 + boardShift, 668, 26}, 0.34f, panel, Fade(gold, 0.48f));
    char stage[40];
    std::snprintf(stage, sizeof(stage), type.get(GuideStep), hintIndex + 1, relay::hintCount);
    type.draw(stage, 58, 708 + boardShift, 15, gold);
    const float textX = 72 + type.width(stage, 15);
    type.drawFitted(type.chinese ? hint.chinese : hint.english, textX, 708 + boardShift, 15, 690 - textX, ink);
}

void control(const InterfaceFont& type, float y, const char* key, Label action, bool active) {
    const float width = std::max(32.0f, type.width(key, 16) + 18);
    const Color color = active ? ink : disabledInk;
    roundedBox({754, y, width, 22}, 0.26f, well, panelEdge);
    type.center(key, 754 + width / 2, y + 3, 16, color);
    type.draw(action, 897, y + 2, 17, color);
}

relay::Score currentScore(const Game& game) {
    return {game.totalRecordedTurns(), game.replayTurn()};
}

void drawRunScore(const Game& game, const InterfaceFont& type, const relay::Progress& progress) {
    const relay::Score score = currentScore(game);
    char text[128];
    std::snprintf(text, sizeof(text), type.get(RunScore), score.recorded, score.replayed, score.total());
    type.draw(Results, 754, 181, 25, ink);
    type.drawFitted(text, 754, 220, 17, 270, ink);
    if (!game.isCustomLevel() && progress.best(game.levelIndex())) {
        const auto& best = progress.best(game.levelIndex());
        std::snprintf(text, sizeof(text), type.get(BestScore), best->total());
        type.drawFitted(text, 754, 252, 17, 270, green);
    }
}

void drawDelayStatus(const Game& game, const InterfaceFont& type) {
    const int turns = game.delayedGateTurns();
    if (game.platePressed('C')) {
        type.draw(DelayHeld, 754, 279, 15, coral);
    } else if (turns > 0) {
        char text[64];
        std::snprintf(text, sizeof(text), type.get(DelayTurns), turns);
        type.draw(text, 754, 279, 15, coral);
    } else {
        type.draw(DelayClosed, 754, 279, 15, mutedInk);
    }
}

void drawChallenge(const Game& game, const InterfaceFont& type, const relay::Progress& progress) {
    const relay::Challenge challenge = relay::challengeFor(game.levelIndex());
    const auto& best = progress.best(game.levelIndex());
    const bool metNow = currentScore(game).total() <= challenge.targetTurns &&
                        (!challenge.noRetry || game.replayRetries() == 0);
    const bool cleared = game.phase() == Phase::Cleared;
    const bool metBefore = !challenge.noRetry && best && best->total() <= challenge.targetTurns;
    const char* status = cleared ? type.get(metNow ? TargetMet : TargetMissed)
                                 : (metBefore ? type.get(TargetBest) : "");
    const float statusX = 1026 - type.width(status, 14);
    char objective[100];
    std::snprintf(objective, sizeof(objective), type.get(challenge.noRetry ? TargetNoRetry : TargetTurns),
                  challenge.targetTurns);
    type.drawFitted(objective, 754, 303, 15, statusX - 762, gold);
    type.draw(status, statusX, 304, 14, (cleared && !metNow) ? mutedInk : green);
}

bool canRetryReplay(const Game& game) {
    return (game.phase() == Phase::Replaying || game.phase() == Phase::Cleared) && game.canUndo();
}

void drawControlsList(const Game& game, const InterfaceFont& type, bool showShadowHint) {
    type.draw(Controls, 754, 171, 25, ink);
    control(type, 222, type.get(MoveKey), MoveAction, true);
    control(type, 256, "Space", WaitAction, true);
    control(type, 290, "Tab", game.doubleShadowLevel() && !game.showingFirstShadow() ? CommitFirst : PlayAction, true);
    control(type, 324, "Z", UndoAction, true);
    control(type, 358, "T", RetryAction, true);
    control(type, 392, "H", showShadowHint ? HintOn : HintOff, true);
    control(type, 426, "R", ResetAction, true);
    if (game.isCustomLevel()) {
        control(type, 460, "Esc", BackToEditorAction, true);
    } else {
        control(type, 460, "K", OpenGuide, true);
        control(type, 494, "Enter", NextAction, true);
        control(type, 528, "1-5", Levels, true);
        control(type, 562, "V", EditorTitle, true);
    }
}

void drawSidebar(const Game& game, const InterfaceFont& type, const relay::Progress& progress,
                 bool showShadowHint, int hintIndex, bool controlsOpen) {
    roundedBox({732, 144, 316, 577}, 0.095f, panel, panelEdge);
    drawButton(type, controlsButton, controlsOpen ? HideControls : ShowControls, mutedInk);
    if (controlsOpen) {
        drawControlsList(game, type, showShadowHint);
        return;
    }

    const bool custom = game.isCustomLevel();
    const bool doubleStage = game.doubleShadowLevel();
    const bool lastLevel = game.levelIndex() + 1 == relay::levelCount;
    const bool delayedStage = !custom && levelNames[game.levelIndex()] == LevelFour;
    if (game.phase() == Phase::Cleared) {
        roundedBox({744, 160, 292, 278}, 0.08f, Fade(green, 0.06f), Fade(green, 0.38f));
        drawRunScore(game, type, progress);
        if (!custom) drawChallenge(game, type, progress);
        drawButton(type, nextResultButton, custom ? BackToEditorAction : (lastLevel ? FinishResult : NextResult), mint);
        drawButton(type, retryResultButton, RetryResult, lavender, canRetryReplay(game));
        return;
    }
    if (game.phase() == Phase::Finished) {
        drawButton(type, nextResultButton, AgainResult, mint);
        return;
    }

    Label help = custom ? CustomIntro : recordHints[game.levelIndex()];
    if (game.phase() == Phase::Replaying) {
        help = custom ? CustomReplay : replayHints[game.levelIndex()];
    } else if (doubleStage) {
        help = game.recordingSecondShadow() ? IntroSecond : IntroFive;
    }
    type.draw(Objective, 754, 171, 23, ink);
    type.drawFitted(type.get(help), 754, 208, 17, 270, mutedInk);
    if (delayedStage) drawDelayStatus(game, type);
    if (doubleStage) type.drawFitted(type.get(DoubleGateRule), 754, 276, 15, 270, sky);
    if (!custom) drawChallenge(game, type, progress);

    DrawLine(754, 327, 1026, 327, panelEdge);
    type.draw(Legend, 754, 337, 20, ink);
    drawPlayer({768, 370}, 9);
    type.draw(Player, 788, 360, 16, mutedInk);
    drawExit({900, 370}, 9);
    type.draw(Exit, 922, 360, 16, mutedInk);
    if (doubleStage) {
        drawShadow({768, 400}, 10, sky);
        type.draw(ShadowOne, 788, 390, 16, sky);
        drawShadow({900, 400}, 10);
        type.draw(ShadowTwo, 922, 390, 16, lavender);
    } else {
        drawShadow({768, 400}, 10);
        type.draw(Shadow, 788, 390, 16, mutedInk);
        drawPlate(type, {900, 400}, 10, delayedStage ? 'C' : 'A', false);
        type.draw(Plate, 922, 390, 16, mutedInk);
    }
    const char exampleGate = delayedStage ? 'C' : 'A';
    drawGate(type, {768, 430}, 10, exampleGate, false);
    type.draw(LockedGate, 788, 420, 16, mutedInk);
    drawGate(type, {900, 430}, 10, exampleGate, true);
    type.draw(OpenGate, 922, 420, 16, mutedInk);

    DrawLine(754, 447, 1026, 447, panelEdge);
    type.draw(Controls, 754, 458, 20, ink);
    float y = 490;
    if (game.phase() == Phase::Replaying || game.recordedTurns() < relay::recordingLimit) {
        control(type, y, type.get(MoveKey), MoveAction, true);
        control(type, y + 30, "Space", WaitAction, true);
        y += 60;
    }
    if (game.canUndo()) {
        control(type, y, "Z", UndoAction, true);
        y += 30;
    }
    if (canRetryReplay(game)) {
        control(type, y, "T", RetryAction, true);
        y += 30;
    }
    if (!custom && hintIndex >= 0) {
        control(type, y, "K", hintIndex + 1 < relay::hintCount ? MoreGuide : CloseGuide, true);
    }
}

void drawFinish(const InterfaceFont& type) {
    DrawRectangle(58, 157 + boardShift, 632, 440, Fade(well, 0.85f));
    roundedBox({116, 269, 516, 193}, 0.17f, panel, Fade(mint, 0.65f));
    drawExit({374, 308}, 13);
    type.center(type.get(Finished), 374, 337, 35, ink);
    type.center(type.get(FinishedHint), 374, 395, 19, mutedInk);
}

enum class EditorNotice { None, Saved, SaveFailed, Copied, CopyBlocked, CopyFailed, Imported, ImportFailed, Undone, Redone };

constexpr std::array<char, 10> editorTiles{'#', '.', 'S', 'E', 'a', 'A', 'b', 'B', 'c', 'C'};
constexpr Rectangle testButton{754, 452, 272, 40};
constexpr Rectangle saveButton{754, 502, 131, 40};
constexpr Rectangle resetButton{895, 502, 131, 40};
constexpr Rectangle copyButton{754, 552, 131, 40};
constexpr Rectangle pasteButton{895, 552, 131, 40};
constexpr Rectangle undoButton{754, 602, 131, 39};
constexpr Rectangle redoButton{895, 602, 131, 39};

constexpr Rectangle paletteButton(std::size_t index) {
    return {754 + static_cast<float>(index % 5) * 55, 228 + static_cast<float>(index / 5) * 78, 50, 70};
}

std::optional<Position> canvasCell(Vector2 mouse) {
    constexpr Rectangle grid{boardX, boardY, relay::columns * cellSize, relay::rows * cellSize};
    if (!CheckCollisionPointRec(mouse, grid)) return std::nullopt;
    return Position{static_cast<int>((mouse.x - boardX) / cellSize),
                    static_cast<int>((mouse.y - boardY) / cellSize)};
}

Label editorIssueLabel(relay::LayoutIssue issue) {
    switch (issue) {
        case relay::LayoutIssue::None: return EditorReady;
        case relay::LayoutIssue::InvalidTile: return EditorInvalid;
        case relay::LayoutIssue::StartCount: return EditorStart;
        case relay::LayoutIssue::ExitCount: return EditorExit;
        case relay::LayoutIssue::GatePair: return EditorPair;
    }
    return EditorInvalid;
}

void drawEditor(const relay::LevelEditor& editor, const InterfaceFont& type, char brush,
                EditorNotice notice, std::optional<Vector2> mouse) {
    drawTitle(type, EditorTitle);
    drawButton(type, backButton, EditorBack, mint);
    drawBoardFrame();
    const auto& layout = editor.layout();
    for (int y = 0; y < relay::rows; ++y) {
        for (int x = 0; x < relay::columns; ++x) {
            drawTile(type, cellCenter({x, y}), layout[y][x], false, false);
        }
    }

    if (mouse) {
        if (const auto cell = canvasCell(*mouse)) {
            const Vector2 at = cellCenter(*cell);
            DrawRectangleLinesEx({at.x - 22, at.y - 22, 44, 44}, 2, mint);
        }
    }

    roundedBox({732, 144, 316, 563}, 0.095f, panel, panelEdge);
    type.draw(EditorTiles, 754, 168, 22, ink);
    type.drawFitted(type.get(EditorPaint), 754, 199, 16, 272, mutedInk);
    for (std::size_t i = 0; i < editorTiles.size(); ++i) {
        const Rectangle box = paletteButton(i);
        const char tile = editorTiles[i];
        const bool selected = brush == tile;
        roundedBox(box, 0.18f, selected ? Fade(mint, 0.13f) : well, selected ? mint : panelEdge);
        drawTile(type, {box.x + box.width / 2, box.y + 25}, tile, false, false);
        const char mark[]{tile, '\0'};
        type.center(mark, box.x + box.width / 2, box.y + 51, 14, selected ? mint : mutedInk);
    }
    type.drawFitted(type.get(EditorTileTypes), 754, 394, 16, 272, mutedInk);
    DrawLine(754, 434, 1026, 434, panelEdge);

    const relay::LayoutIssue issue = editor.issue();
    const bool valid = issue == relay::LayoutIssue::None;
    drawButton(type, testButton, EditorPlay, mint, valid);
    drawButton(type, saveButton, EditorSave, ink);
    drawButton(type, resetButton, EditorReset, mutedInk);
    drawButton(type, copyButton, EditorCopy, ink, valid);
    drawButton(type, pasteButton, EditorPaste, ink);
    drawButton(type, undoButton, EditorUndo, ink, editor.canUndo());
    drawButton(type, redoButton, EditorRedo, ink, editor.canRedo());
    type.drawFitted(type.get(editorIssueLabel(issue)), 754, 654, 16, 272, valid ? mutedInk : gold);

    Label message = EditorSaved;
    Color color = gold;
    switch (notice) {
        case EditorNotice::None: return;
        case EditorNotice::Saved: message = EditorSaved; color = green; break;
        case EditorNotice::SaveFailed: message = EditorSaveFailed; break;
        case EditorNotice::Copied: message = EditorCopied; color = green; break;
        case EditorNotice::CopyBlocked: message = EditorCopyBlocked; break;
        case EditorNotice::CopyFailed: message = EditorCopyFailed; break;
        case EditorNotice::Imported: message = EditorImported; color = green; break;
        case EditorNotice::ImportFailed: message = EditorImportFailed; break;
        case EditorNotice::Undone: message = EditorUndone; color = green; break;
        case EditorNotice::Redone: message = EditorRedone; color = green; break;
    }
    type.drawFitted(type.get(message), 754, 679, 16, 272, color);
}

Rectangle canvasViewport() {
    const float width = static_cast<float>(GetScreenWidth());
    const float height = static_cast<float>(GetScreenHeight());
    const float scale = std::min(width / screenWidth, height / screenHeight);
    const float canvasWidth = screenWidth * scale;
    const float canvasHeight = screenHeight * scale;
    return {(width - canvasWidth) / 2, (height - canvasHeight) / 2, canvasWidth, canvasHeight};
}

std::optional<Vector2> mouseOnCanvas(Rectangle viewport) {
    const Vector2 mouse = GetMousePosition();
    if (viewport.width <= 0 || viewport.height <= 0 || !CheckCollisionPointRec(mouse, viewport)) {
        return std::nullopt;
    }
    return Vector2{(mouse.x - viewport.x) * screenWidth / viewport.width,
                   (mouse.y - viewport.y) * screenHeight / viewport.height};
}

void selectUnlockedLevel(Game& game, const relay::Progress& progress, std::size_t level, int& hintIndex) {
    if (progress.unlocked(level) && game.selectLevel(level)) hintIndex = -1;
}

bool readControls(Game& game, relay::Progress& progress, const std::filesystem::path& progressPath,
                  bool& showShadowHint, std::optional<Vector2> mouse, bool& progressSaved, int& hintIndex,
                  PlayUi& ui) {
    const bool custom = game.isCustomLevel();
    // Each press is one turn. Holding a key will not accidentally fill the recording.
    for (int key = GetKeyPressed(); key != 0; key = GetKeyPressed()) {
        const bool wasCleared = game.phase() == Phase::Cleared;
        const auto before = GateFeedback::snapshot(game);
        const auto previousLevel = game.levelIndex();
        bool resetFeedback = false;
        switch (key) {
            case KEY_UP: case KEY_W: game.step(Move::Up); break;
            case KEY_DOWN: case KEY_S: game.step(Move::Down); break;
            case KEY_LEFT: case KEY_A: game.step(Move::Left); break;
            case KEY_RIGHT: case KEY_D: game.step(Move::Right); break;
            case KEY_SPACE: game.step(Move::Wait); break;
            case KEY_TAB: resetFeedback = game.beginReplay(); break;
            case KEY_Z: game.undo(); break;
            case KEY_T:
                if (canRetryReplay(game)) resetFeedback = game.retryReplay();
                break;
            case KEY_F1: ui.controlsOpen = !ui.controlsOpen; break;
            case KEY_H: showShadowHint = !showShadowHint; break;
            case KEY_K:
                if (!custom && game.phase() != Phase::Finished) {
                    hintIndex = hintIndex + 1 == relay::hintCount ? -1 : hintIndex + 1;
                }
                break;
            case KEY_R:
                if (game.phase() != Phase::Finished) {
                    game.restart();
                    resetFeedback = true;
                    if (!custom) hintIndex = -1;
                }
                break;
            case KEY_ENTER:
                if (!custom && (wasCleared || game.phase() == Phase::Finished)) {
                    game.advance();
                    resetFeedback = true;
                    hintIndex = -1;
                }
                break;
            case KEY_V:
                if (!custom) return true;
                break;
            case KEY_ESCAPE:
                if (custom) return true;
                break;
            default:
                if (custom) break;
                if (key >= KEY_ONE && key < KEY_ONE + static_cast<int>(relay::levelCount)) {
                    const auto level = static_cast<std::size_t>(key - KEY_ONE);
                    selectUnlockedLevel(game, progress, level, hintIndex);
                    resetFeedback = progress.unlocked(level);
                } else if (key >= KEY_KP_1 && key < KEY_KP_1 + static_cast<int>(relay::levelCount)) {
                    const auto level = static_cast<std::size_t>(key - KEY_KP_1);
                    selectUnlockedLevel(game, progress, level, hintIndex);
                    resetFeedback = progress.unlocked(level);
                }
                break;
        }
        if (resetFeedback || game.levelIndex() != previousLevel) ui.feedback = {};
        else ui.feedback.observe(before, game, GetTime());
        if (!custom && !wasCleared && game.phase() == Phase::Cleared) {
            progress.recordClear(game.levelIndex(), currentScore(game));
            progressSaved = progress.save(progressPath);
            if (!progressSaved) TraceLog(LOG_WARNING, "Shadow Relay could not save progress");
        }
    }

    if (!mouse || !IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return false;
    if (CheckCollisionPointRec(*mouse, controlsButton)) ui.controlsOpen = !ui.controlsOpen;
    if (CheckCollisionPointRec(*mouse, phaseButton) && canCommitRecording(game)) {
        game.beginReplay();
        ui.feedback = {};
    }
    if (!ui.controlsOpen && (game.phase() == Phase::Cleared || game.phase() == Phase::Finished)) {
        if (CheckCollisionPointRec(*mouse, nextResultButton)) {
            if (custom) return true;
            game.advance();
            hintIndex = -1;
            ui.feedback = {};
        } else if (game.phase() == Phase::Cleared && CheckCollisionPointRec(*mouse, retryResultButton)) {
            if (game.retryReplay()) ui.feedback = {};
        }
    }
    if (custom) return CheckCollisionPointRec(*mouse, backButton);
    if (CheckCollisionPointRec(*mouse, openEditorButton)) return true;
    for (std::size_t level = 0; level < relay::levelCount; ++level) {
        if (CheckCollisionPointRec(*mouse, levelButton(level))) {
            selectUnlockedLevel(game, progress, level, hintIndex);
            if (progress.unlocked(level)) ui.feedback = {};
            break;
        }
    }
    return false;
}

bool readEditorControls(relay::LevelEditor& editor, char& brush, EditorNotice& notice,
                        const std::filesystem::path& editorPath, std::optional<Vector2> mouse,
                        std::optional<Game>& testGame) {
    bool play = false;
    bool save = false;
    bool copy = false;
    bool paste = false;
    bool undo = false;
    bool redo = false;
    for (int key = GetKeyPressed(); key != 0; key = GetKeyPressed()) {
        if (key == KEY_ESCAPE) {
            editor.endStroke();
            return true;
        }
        if (key == KEY_ENTER || key == KEY_KP_ENTER) play = true;
        if (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) {
            if (key == KEY_S) save = true;
            if (key == KEY_C) copy = true;
            if (key == KEY_V) paste = true;
            const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
            if (key == KEY_Z && !shift) undo = true;
            if (key == KEY_Y || (key == KEY_Z && shift)) redo = true;
        }
    }

    if (mouse && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (CheckCollisionPointRec(*mouse, backButton)) {
            editor.endStroke();
            return true;
        }
        play = play || CheckCollisionPointRec(*mouse, testButton);
        save = save || CheckCollisionPointRec(*mouse, saveButton);
        copy = copy || CheckCollisionPointRec(*mouse, copyButton);
        paste = paste || CheckCollisionPointRec(*mouse, pasteButton);
        undo = undo || CheckCollisionPointRec(*mouse, undoButton);
        redo = redo || CheckCollisionPointRec(*mouse, redoButton);
        if (CheckCollisionPointRec(*mouse, resetButton)) {
            editor.reset();
            notice = EditorNotice::None;
        }
        for (std::size_t i = 0; i < editorTiles.size(); ++i) {
            if (CheckCollisionPointRec(*mouse, paletteButton(i))) {
                brush = editorTiles[i];
                break;
            }
        }
    }

    const bool erase = IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    const bool paint = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) editor.endStroke();
    if (undo || redo) {
        if (undo ? editor.undo() : editor.redo()) notice = undo ? EditorNotice::Undone : EditorNotice::Redone;
    } else if (mouse && (erase || paint)) {
        if (const auto cell = canvasCell(*mouse)) {
            editor.beginStroke();
            const char tile = erase ? '.' : brush;
            if (editor.layout()[cell->y][cell->x] != tile) {
                editor.paint(*cell, tile);
                notice = EditorNotice::None;
            }
        }
    } else if (!erase && !paint) {
        editor.endStroke();
    }
    if (paste) {
        const char* clipboard = GetClipboardText();
        notice = clipboard && editor.importShareCode(clipboard) ? EditorNotice::Imported : EditorNotice::ImportFailed;
    }
    if (copy) {
        const auto code = editor.shareCode();
        if (code.empty()) {
            notice = EditorNotice::CopyBlocked;
        } else {
            SetClipboardText(code.c_str());
            const char* clipboard = GetClipboardText();
            notice = clipboard && code == clipboard ? EditorNotice::Copied : EditorNotice::CopyFailed;
        }
    }
    if (save) notice = editor.save(editorPath) ? EditorNotice::Saved : EditorNotice::SaveFailed;
    if (play && editor.issue() == relay::LayoutIssue::None) {
        editor.endStroke();
        testGame.emplace();
        if (!testGame->playCustomLevel(editor.layout())) testGame.reset();
    }
    return false;
}

}  // namespace

int main() {
#ifdef _WIN32
    disableGameInputMethod();
#endif
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1024, 723, "Shadow Relay");
    SetWindowMinSize(790, 558);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    const InterfaceFont type = loadInterfaceFont();
    if (type.chinese) SetWindowTitle(u8"影子接力 | Shadow Relay");
    SetTextLineSpacing(9);
    const RenderTexture2D canvas = LoadRenderTexture(screenWidth, screenHeight);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);
    Game game;
    std::optional<Game> testGame;
    const std::filesystem::path editorPath = relay::defaultEditorPath();
    relay::LevelEditor editor = relay::LevelEditor::load(editorPath);
    bool editing = false;
    char brush = '#';
    EditorNotice editorNotice = EditorNotice::None;
    const std::filesystem::path progressPath = relay::defaultProgressPath();
    relay::Progress progress = relay::Progress::load(progressPath);
    bool showShadowHint = true;
    bool progressSaved = true;
    int hintIndex = -1;
    PlayUi playUi;
    constexpr Rectangle source{0, 0, screenWidth, -screenHeight};

    while (!WindowShouldClose()) {
        const Rectangle viewport = canvasViewport();
        const auto mouse = mouseOnCanvas(viewport);
        if (testGame) {
            if (readControls(*testGame, progress, progressPath, showShadowHint, mouse, progressSaved, hintIndex, playUi)) {
                testGame.reset();
                playUi = {};
            }
        } else if (editing) {
            if (readEditorControls(editor, brush, editorNotice, editorPath, mouse, testGame)) editing = false;
        } else {
            editing = readControls(game, progress, progressPath, showShadowHint, mouse, progressSaved, hintIndex, playUi);
            if (editing) playUi = {};
        }

        BeginTextureMode(canvas);
        ClearBackground(background);
        if (editing && !testGame) {
            drawEditor(editor, type, brush, editorNotice, mouse);
        } else {
            const Game& activeGame = testGame ? *testGame : game;
            drawHeader(activeGame, type, progress, progressSaved);
            drawPhaseStrip(activeGame, type);
            drawBoard(activeGame, type, showShadowHint, playUi.feedback);
            drawTimeline(activeGame, type);
            drawGuide(activeGame, type, hintIndex);
            drawSidebar(activeGame, type, progress, showShadowHint, hintIndex, playUi.controlsOpen);
            if (activeGame.phase() == Phase::Finished) drawFinish(type);
        }
        EndTextureMode();

        BeginDrawing();
        ClearBackground(background);
        DrawTexturePro(canvas.texture, source, viewport, {0, 0}, 0, WHITE);
        EndDrawing();
    }

    UnloadRenderTexture(canvas);
    if (type.font.texture.id != GetFontDefault().texture.id) UnloadFont(type.font);
    CloseWindow();
    return 0;
}
