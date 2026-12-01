#include "game.hpp"
#include "raylib.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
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
constexpr int screenHeight = 736;
constexpr int cellSize = 48;
constexpr int boardX = 62;
constexpr int boardY = 161;

constexpr Color background{13, 20, 31, 255};
constexpr Color panel{21, 30, 44, 255};
constexpr Color panelEdge{42, 55, 74, 255};
constexpr Color well{11, 18, 27, 255};
constexpr Color ink{237, 244, 248, 255};
constexpr Color mutedInk{168, 186, 203, 255};
constexpr Color disabledInk{116, 133, 150, 255};
constexpr Color mint{110, 232, 209, 255};
constexpr Color lavender{204, 185, 255, 255};
constexpr Color green{153, 233, 139, 255};
constexpr Color gold{247, 185, 110, 255};
constexpr Color blue{149, 181, 255, 255};

struct Text {
    const char* chinese;
    const char* english;
};

enum Label {
    Title, Levels, Recording, Replaying, Cleared, Finished, Objective, Legend,
    Player, Shadow, Exit, Plate, LockedGate, OpenGate, Controls, MoveKey,
    MoveAction, WaitAction, PlayAction, UndoAction, ResetAction, NextAction, AgainAction,
    Trace, Progress, ShadowStopped, NextHint, FinalHint, FinishedHint, LastAction,
    LevelOne, LevelTwo, LevelThree, IntroOne, IntroTwo, IntroThree, HelpOne,
    HelpTwo, HelpThree, LabelCount
};

constexpr std::array<Text, LabelCount> labels{{
    {u8"影子接力", "SHADOW RELAY"},
    {u8"关卡", "LEVELS"},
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
    {u8"重开本关", "Restart level"},
    {u8"下一关", "Next level"},
    {u8"再玩一次", "Play again"},
    {u8"录制步数", "Recorded turns"},
    {u8"影子进度", "Shadow progress"},
    {u8"影子已停在最后一格", "Shadow holding its last tile"},
    {u8"已抵达出口。\n按 Enter 进入下一关。", "You reached the exit.\nPress Enter for the next level."},
    {u8"已抵达出口。\n按 Enter 查看通关结果。", "You reached the exit.\nPress Enter to finish."},
    {u8"按 Enter 从第一关重新开始。", "Press Enter to play from level one."},
    {u8"查看通关结果", "Finish"},
    {u8"第一次回放", "First replay"},
    {u8"留在踏板上", "Hold the plate"},
    {u8"两道门", "Two gates"},
    {u8"先走几步，再按 Tab 回放。\n回到起点后，走到绿色出口。",
     "Take a few steps, then press Tab.\nFrom the start, reach the green exit."},
    {u8"走到 A 踏板后按 Tab。\n回放结束时，影子会留在踏板上。",
     "Reach plate A, then press Tab.\nYour shadow stays there after replay."},
    {u8"先踩 A，再走到 B 后按 Tab。\n在 A 上按一次空格，留出过门时间。",
     "Step on A, then reach B and press Tab.\nWait once on A to allow time to cross."},
    {u8"每走一步，影子也走一步。\n绕过墙壁，走到绿色出口。",
     "Your shadow moves with each turn.\nGo around the wall to the green exit."},
    {u8"影子踩住 A 时，A 门开启。\n穿过 A 门，抵达绿色出口。",
     "Gate A opens while A is held.\nCross it and reach the green exit."},
    {u8"门开启时穿过对应的门。\n按空格可等待影子踩上踏板。",
     "Cross each gate while it is open.\nPress Space to let the shadow catch up."},
}};

constexpr std::array<Label, relay::levelCount> levelNames{LevelOne, LevelTwo, LevelThree};
constexpr std::array<Label, relay::levelCount> recordHints{IntroOne, IntroTwo, IntroThree};
constexpr std::array<Label, relay::levelCount> replayHints{HelpOne, HelpTwo, HelpThree};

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

    void center(const char* value, float x, float y, float size, Color color) const {
        draw(value, x - width(value, size) / 2, y, size, color);
    }
};

InterfaceFont loadInterfaceFont() {
    const char* windows = std::getenv("WINDIR");
    if (!windows) return {GetFontDefault(), false};

    std::vector<int> codepoints;
    for (int cp = 32; cp <= 126; ++cp) codepoints.push_back(cp);
    for (const Text& label : labels) {
        for (const char* next = label.chinese; *next != '\0';) {
            int bytes = 0;
            const int cp = GetCodepointNext(next, &bytes);
            if (cp > 126) codepoints.push_back(cp);
            next += bytes;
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

void drawShadow(Vector2 at, float size) {
    DrawPolyLinesEx(at, 6, size, 0, 4.5f, well);
    DrawPolyLinesEx(at, 6, size, 0, 2, lavender);
}

void drawExit(Vector2 at, float size) {
    DrawCircleV(at, size + 3, Fade(green, 0.17f));
    DrawRing(at, size - 2, size, 0, 360, 32, green);
    DrawRectangleRec({at.x - 2, at.y - size / 2, 4, size}, green);
}

void drawPlate(const InterfaceFont& type, Vector2 at, float size, char letter, bool pressed) {
    const Color color = letter == 'A' ? gold : blue;
    roundedBox({at.x - size, at.y - size, size * 2, size * 2}, 0.28f,
               Fade(color, pressed ? 0.55f : 0.12f), color);
    const char mark[]{letter, '\0'};
    type.center(mark, at.x, at.y - size * 0.58f, size * 1.16f, pressed ? well : color);
}

void drawGate(const InterfaceFont& type, Vector2 at, float size, char letter, bool open) {
    const Color color = open ? green : (letter == 'A' ? gold : blue);
    const float halfWidth = size * 0.76f;
    if (!open) {
        DrawRectangleRec({at.x - halfWidth, at.y - size, halfWidth * 2, size * 2}, Fade(color, 0.24f));
        DrawLineEx({at.x - halfWidth, at.y - size}, {at.x + halfWidth, at.y - size}, 2, color);
        DrawLineEx({at.x - halfWidth, at.y + size}, {at.x + halfWidth, at.y + size}, 2, color);
    }
    DrawLineEx({at.x - halfWidth, at.y - size}, {at.x - halfWidth, at.y + size}, 2.5f, color);
    DrawLineEx({at.x + halfWidth, at.y - size}, {at.x + halfWidth, at.y + size}, 2.5f, color);
    const char mark[]{letter, '\0'};
    type.center(mark, at.x, at.y - size * 0.56f, size * 1.12f, color);
}

void drawBoard(const Game& game, const InterfaceFont& type) {
    roundedBox({40, 144, 668, 466}, 0.065f, panel, panelEdge);
    DrawRectangle(boardX - 3, boardY - 3, relay::columns * cellSize + 6,
                  relay::rows * cellSize + 6, well);

    for (int y = 0; y < relay::rows; ++y) {
        for (int x = 0; x < relay::columns; ++x) {
            const Position position{x, y};
            const char tile = game.tileAt(position);
            const Vector2 at = cellCenter(position);
            const Rectangle cell{at.x - 22, at.y - 22, 44, 44};

            if (tile == '#') {
                DrawRectangleRec(cell, {26, 37, 53, 255});
                DrawRectangleRec({cell.x + 2, cell.y + 2, 40, 2}, {38, 51, 69, 255});
                continue;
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
                case 'a': case 'b': {
                    const char letter = tile == 'a' ? 'A' : 'B';
                    drawPlate(type, at, 17, letter, game.gateOpen(letter));
                    break;
                }
                case 'A': case 'B':
                    drawGate(type, at, 16, tile, game.gateOpen(tile));
                    break;
                default:
                    DrawCircleV(at, 1.5f, {78, 101, 118, 255});
                    break;
            }
        }
    }

    for (const Position position : game.recording()) {
        const Vector2 at = cellCenter(position);
        DrawCircleV({at.x - 15, at.y + 15}, 2.5f, Fade(lavender, 0.55f));
    }

    if (game.phase() != Phase::Recording) drawShadow(cellCenter(game.shadow()), 19);
    drawPlayer(cellCenter(game.player()), 12);
}

void drawHeader(const Game& game, const InterfaceFont& type) {
    DrawPolyLinesEx({49, 41}, 4, 8, 0, 1.8f, mint);
    DrawPoly({49, 41}, 4, 3, 0, mint);
    type.draw(Title, 68, 30, 19, mint);
    type.draw(levelNames[game.levelIndex()], 39, 60, 46, ink);
    type.draw(Levels, 862, 32, 17, mutedInk);

    for (std::size_t i = 0; i < relay::levelCount; ++i) {
        const float x = 862 + static_cast<float>(i) * 65;
        const bool active = i == game.levelIndex() && game.phase() != Phase::Finished;
        const bool complete = i < game.levelIndex() || (active && game.phase() == Phase::Cleared)
                              || game.phase() == Phase::Finished;
        const Color fill = complete ? Color{36, 75, 69, 255} : panel;
        const Color border = active || complete ? Fade(mint, active ? 1.0f : 0.55f) : panelEdge;
        roundedBox({x, 57, 56, 43}, 0.25f, fill, border);
        const char level[]{static_cast<char>('1' + i), '\0'};
        type.center(level, x + 28, 65, 23, active || complete ? mint : mutedInk);
    }

    DrawLine(40, 122, 1048, 122, panelEdge);
}

void drawTimeline(const Game& game, const InterfaceFont& type) {
    roundedBox({40, 624, 668, 83}, 0.20f, panel, panelEdge);
    const bool recording = game.phase() == Phase::Recording;
    const std::size_t count = game.recordedTurns();
    const std::size_t progress = std::min(game.replayTurn(), count);
    char turns[32];
    std::snprintf(turns, sizeof(turns), "%zu / %zu", recording ? count : progress,
                  recording ? relay::recordingLimit : count);
    const Label heading = recording ? Trace : Progress;
    type.draw(heading, 58, 635, 18, mutedInk);
    if (!recording && progress == count) {
        type.draw(ShadowStopped, 72 + type.width(type.get(heading), 18), 636, 16, lavender);
    }
    type.draw(turns, 689 - type.width(turns, 18), 635, 18, ink);

    constexpr float slotWidth = 34;
    constexpr float slotGap = 5.5f;
    for (std::size_t i = 0; i < relay::recordingLimit; ++i) {
        const float x = 58 + static_cast<float>(i) * (slotWidth + slotGap);
        const bool filled = i < count;
        const bool reached = i < progress;
        const bool current = !recording && progress == i + 1;
        const Color fill = filled ? (recording ? Color{36, 78, 76, 255}
                                               : Color{53, 44, 77, 255}) : well;
        const Color edge = reached ? lavender : (filled && recording ? Fade(mint, 0.52f) : panelEdge);
        roundedBox({x, 664, slotWidth, 24}, 0.27f, current ? lavender : fill, edge);
        if (!filled) continue;

        const char tile = game.tileAt(game.recording()[i]);
        const Color glyph = current ? well : (recording ? mint : lavender);
        if (tile == 'a' || tile == 'b') {
            const char plate[]{tile == 'a' ? 'A' : 'B', '\0'};
            type.center(plate, x + slotWidth / 2, 667, 16, glyph);
        } else {
            DrawCircleV({x + slotWidth / 2, 676}, 2, glyph);
        }
    }
}

void control(const InterfaceFont& type, float y, const char* key, Label action, bool active) {
    const float width = std::max(32.0f, type.width(key, 16) + 18);
    const Color color = active ? ink : disabledInk;
    roundedBox({754, y, width, 25}, 0.26f, well, panelEdge);
    type.center(key, 754 + width / 2, y + 4, 16, color);
    type.draw(action, 897, y + 3, 17, color);
}

void drawSidebar(const Game& game, const InterfaceFont& type) {
    roundedBox({732, 144, 316, 563}, 0.095f, panel, panelEdge);
    Label state = Recording;
    Label help = recordHints[game.levelIndex()];
    Color status = mint;
    const bool lastLevel = game.levelIndex() + 1 == relay::levelCount;
    switch (game.phase()) {
        case Phase::Recording: break;
        case Phase::Replaying:
            state = Replaying;
            help = replayHints[game.levelIndex()];
            status = lavender;
            break;
        case Phase::Cleared:
            state = Cleared;
            help = lastLevel ? FinalHint : NextHint;
            status = green;
            break;
        case Phase::Finished:
            state = Finished;
            help = FinishedHint;
            status = green;
            break;
    }

    roundedBox({754, 166, type.width(type.get(state), 16) + 39, 31},
               0.70f, Fade(status, 0.10f), Fade(status, 0.45f));
    DrawCircle(768, 181, 3.4f, status);
    type.draw(state, 781, 172, 16, status);
    type.draw(Objective, 754, 217, 22, ink);
    const float textWidth = type.width(type.get(help), 17);
    const float textSize = textWidth > 272 ? 17 * 272 / textWidth : 17;
    type.draw(help, 754, 253, textSize, mutedInk);

    DrawLine(754, 314, 1026, 314, panelEdge);
    type.draw(Legend, 754, 326, 21, ink);
    drawPlayer({768, 366}, 9);
    type.draw(Player, 788, 356, 16, mutedInk);
    drawShadow({900, 366}, 10);
    type.draw(Shadow, 922, 356, 16, mutedInk);
    drawExit({768, 397}, 9);
    type.draw(Exit, 788, 387, 16, mutedInk);
    drawPlate(type, {900, 397}, 10, 'A', false);
    type.draw(Plate, 922, 387, 16, mutedInk);
    drawGate(type, {768, 428}, 10, 'A', false);
    type.draw(LockedGate, 788, 418, 16, mutedInk);
    drawGate(type, {900, 428}, 10, 'A', true);
    type.draw(OpenGate, 922, 418, 16, mutedInk);

    DrawLine(754, 455, 1026, 455, panelEdge);
    type.draw(Controls, 754, 469, 21, ink);
    const bool canStep = game.phase() == Phase::Replaying ||
                         (game.phase() == Phase::Recording && game.recordedTurns() < relay::recordingLimit);
    const bool canReplay = game.phase() == Phase::Recording && game.recordedTurns() > 0;
    const bool canContinue = game.phase() == Phase::Cleared || game.phase() == Phase::Finished;
    const Label advance = game.phase() == Phase::Finished ? AgainAction : (lastLevel ? LastAction : NextAction);
    control(type, 504, type.get(MoveKey), MoveAction, canStep);
    control(type, 536, "Space", WaitAction, canStep);
    control(type, 568, "Tab", PlayAction, canReplay);
    control(type, 600, "Z", UndoAction, game.canUndo());
    control(type, 632, "R", ResetAction, game.phase() != Phase::Finished);
    control(type, 664, "Enter", advance, canContinue);
}

void drawFinish(const InterfaceFont& type) {
    DrawRectangle(58, 157, 632, 440, Fade(well, 0.85f));
    roundedBox({116, 269, 516, 193}, 0.17f, panel, Fade(mint, 0.65f));
    drawExit({374, 308}, 13);
    type.center(type.get(Finished), 374, 337, 35, ink);
    type.center(type.get(FinishedHint), 374, 395, 19, mutedInk);
}

void readControls(Game& game) {
    // Each press is one turn. Holding a key will not accidentally fill the recording.
    for (int key = GetKeyPressed(); key != 0; key = GetKeyPressed()) {
        switch (key) {
            case KEY_UP: case KEY_W: game.step(Move::Up); break;
            case KEY_DOWN: case KEY_S: game.step(Move::Down); break;
            case KEY_LEFT: case KEY_A: game.step(Move::Left); break;
            case KEY_RIGHT: case KEY_D: game.step(Move::Right); break;
            case KEY_SPACE: game.step(Move::Wait); break;
            case KEY_TAB: game.beginReplay(); break;
            case KEY_Z: game.undo(); break;
            case KEY_R:
                if (game.phase() != Phase::Finished) game.restart();
                break;
            case KEY_ENTER: game.advance(); break;
            default: break;
        }
    }
}

}  // namespace

int main() {
#ifdef _WIN32
    disableGameInputMethod();
#endif
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1024, 693, "Shadow Relay");
    SetWindowMinSize(790, 535);
    SetTargetFPS(60);

    const InterfaceFont type = loadInterfaceFont();
    if (type.chinese) SetWindowTitle(u8"影子接力 | Shadow Relay");
    SetTextLineSpacing(9);
    const RenderTexture2D canvas = LoadRenderTexture(screenWidth, screenHeight);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);
    Game game;

    while (!WindowShouldClose()) {
        readControls(game);

        BeginTextureMode(canvas);
        ClearBackground(background);
        drawHeader(game, type);
        drawBoard(game, type);
        drawTimeline(game, type);
        drawSidebar(game, type);
        if (game.phase() == Phase::Finished) drawFinish(type);
        EndTextureMode();

        const float width = static_cast<float>(GetScreenWidth());
        const float height = static_cast<float>(GetScreenHeight());
        const float scale = std::min(width / screenWidth, height / screenHeight);
        const Rectangle source{0, 0, screenWidth, -screenHeight};
        const Rectangle destination{(width - screenWidth * scale) / 2, (height - screenHeight * scale) / 2,
                                    screenWidth * scale, screenHeight * scale};
        BeginDrawing();
        ClearBackground(background);
        DrawTexturePro(canvas.texture, source, destination, {0, 0}, 0, WHITE);
        EndDrawing();
    }

    UnloadRenderTexture(canvas);
    if (type.font.texture.id != GetFontDefault().texture.id) UnloadFont(type.font);
    CloseWindow();
    return 0;
}
