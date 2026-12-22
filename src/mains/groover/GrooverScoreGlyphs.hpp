#pragma once

#include <array>

namespace groover {

struct ScoreGlyphBounds {
    int advance;
    int top;
    int bottom;
};

inline constexpr float kScoreFontUnits = 1000.0F;

inline constexpr std::array<unsigned, 4> kScoreHeads{0xE0A0, 0xE0A2, 0xE0A3, 0xE0A4};

inline constexpr std::array<ScoreGlyphBounds, 4> kScoreHeadGlyphs{{
    {599, -155, 155},
    {422, -125, 125},
    {295, -125, 125},
    {295, -125, 125},
}};

inline constexpr std::array<ScoreGlyphBounds, 12> kScoreRestGlyphs{{
    {126, -250, 0},
    {283, -9, 135},
    {283, -142, 2},
    {270, -373, 375},
    {250, -174, 251},
    {320, -179, 500},
    {363, -426, 500},
    {424, -430, 753},
    {485, -689, 750},
    {541, -696, 1000},
    {604, -944, 1000},
    {668, -1197, 993},
}};

inline constexpr std::array<ScoreGlyphBounds, 8> kScoreFlagGlyphs{{
    {264, -9, 810},
    {279, -2, 813},
    {262, -149, 812},
    {262, -347, 812},
    {259, -533, 812},
    {268, -704, 812},
    {268, -891, 812},
    {272, -1079, 812},
}};

inline constexpr int kScoreTupletGlyphTop = -375;

}  // namespace groover
