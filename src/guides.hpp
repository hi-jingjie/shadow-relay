#pragma once

#include "game.hpp"

#include <array>

namespace relay {

struct HintText {
    const char* chinese;
    const char* english;
};

struct Challenge {
    std::size_t targetTurns;
    bool noRetry;
};

inline constexpr int hintCount = 2;

inline constexpr HintText hintText(std::size_t level, int index) {
    constexpr std::array<std::array<HintText, hintCount>, levelCount> hints{{
        {{{u8"先录一小段路线，再按 Tab。", "Record a short route, then press Tab."},
          {u8"从中间那堵墙的上方或下方绕行。", "Go above or below the central wall."}}},
        {{{u8"让影子最后留在 A 踏板上。", "Leave the shadow on plate A."},
          {u8"录制时向右两格，再向上两格。", "Record two moves right, then two up."}}},
        {{{u8"让影子先踩 A，再踩 B。", "Have the shadow hold A, then B."},
          {u8"在 A 上等一回合，再向右走向 B。", "Wait once on A before walking to B."}}},
        {{{u8"让影子先踩 C，再留在 A。", "Step on C, then leave the shadow on A."},
          {u8"影子离开 C 时，你应该已到门前。", "Be near gate C when the shadow leaves C."}}},
        {{{u8"让两个影子分别留在 A 和 B。", "Leave one shadow on each plate."},
          {u8"第一轮停在 A，第二轮经过 A 去 B。", "End round one on A, then walk past A to B."}}},
    }};
    if (level >= hints.size() || index < 0 || index >= hintCount) return {"", ""};
    return hints[level][static_cast<std::size_t>(index)];
}

inline constexpr Challenge challengeFor(std::size_t level) {
    constexpr std::array<Challenge, levelCount> challenges{{
        {14, false}, {12, false}, {14, true}, {12, false}, {15, true},
    }};
    return level < challenges.size() ? challenges[level] : Challenge{0, false};
}

}  // namespace relay
