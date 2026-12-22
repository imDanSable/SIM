#pragma once

#include <array>

#include "Groover.hpp"
#include "GrooverScore.hpp"

#include "../../theme/Palette.hpp"
#include "../../theme/Theme.hpp"

namespace groover {

inline constexpr palette::ThemedColor kGroupInk{palette::Color::iceBlue, palette::coolOutline.dark,
                                                palette::Color::railGray};

inline constexpr palette::ThemedColor kEnteredGroupInk = palette::lcdCvIndicator;
inline constexpr palette::ThemedColor kScoreInk{
    palette::mutedOutline.vapor, palette::mutedOutline.dark, palette::Color::graphite};
inline constexpr palette::ThemedColor kScoreGrid{
    palette::dimOutline.vapor, palette::dimOutline.dark, palette::Color::railGray};

inline constexpr float kPlayedBeat = 0.35F;

[[nodiscard]] inline NVGcolor themed(const palette::ThemedColor& color, float alpha = 1.0F)
{ return nvgTransRGBAf(palette::rgb(color.forTheme(currentTheme())), alpha); }

using PageCaches = std::array<rack::widget::FramebufferWidget*, 2>;
void advanceTurn(PageTurn& turn, const PageCaches& caches);
void drawTurn(const rack::widget::Widget::DrawArgs& args,
              const PageTurn& turn,
              const PageCaches& caches);

std::array<char, 4> utf8(unsigned codePoint);

void drawDigits(NVGcontext* vg, unsigned zero, int value, float x, float y);
inline constexpr unsigned kTimeSigDigit = 0xE080;

}  // namespace groover
