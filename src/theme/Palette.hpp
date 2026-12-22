#pragma once

#include <cstdint>

#include <nanovg.h>

#include "Theme.hpp"

namespace palette {

enum class Color : std::uint32_t {
#define SIM_COLOR(name, rgb) name = rgb,
#define SIM_THEME_COLOR(name, vapor, dark, light)
#include "ThemeColors.inc"
#undef SIM_THEME_COLOR
#undef SIM_COLOR
};

struct ThemedColor {
    Color vapor;
    Color dark;
    Color light;

    [[nodiscard]] constexpr Color forTheme(ThemeId theme) const noexcept
    {
        switch (theme) {
            case ThemeId::Dark: return dark;
            case ThemeId::Light: return light;
            default: return vapor;
        }
    }
};

#define SIM_COLOR(name, rgb)
#define SIM_THEME_COLOR(name, vapor, dark, light) \
    inline constexpr ThemedColor name{Color::vapor, Color::dark, Color::light};
#include "ThemeColors.inc"
#undef SIM_THEME_COLOR
#undef SIM_COLOR

inline constexpr ThemedColor chainOutline{titleOutline.vapor, panelAccent.dark, panelAccent.light};
inline constexpr ThemedColor lcdBackground{Color::lcdDarkGray, Color::lcdDarkGray,
                                           Color::lcdLightGray};
inline constexpr ThemedColor lightOutline{panelBackground.vapor, panelBackground.dark,
                                          Color::railGray};

inline constexpr Color switchGlowYellow = Color::amber;
inline constexpr Color switchGlowBlue = Color::blue;
inline constexpr Color switchGlowPink = Color::pink;
inline constexpr Color switchGlowGreen = Color::green;
inline constexpr Color segmentRange = Color::amber;
inline constexpr Color segmentRail = Color::railGray;
inline constexpr Color segmentActive = Color::white;
inline constexpr Color segmentAlternateActive = Color::iceBlue;
inline constexpr Color lcdOutline = Color::lcdBorderGray;
inline constexpr Color overflowWarning = Color::alarmRed;
inline constexpr Color cvIndicator = Color::iceBlue;
inline constexpr Color cvIndicatorClamped = Color::amber;
inline constexpr ThemedColor lcdCvIndicator{cvIndicator, cvIndicator, Color::deepTeal};
inline constexpr ThemedColor lcdCvIndicatorClamped{cvIndicatorClamped, cvIndicatorClamped,
                                                   Color::umber};
inline constexpr std::uint8_t kSwitchGlowAlpha = 0xa0U;
inline constexpr float pageTintAlpha(ThemeId theme)
{ return theme == ThemeId::Light ? 0.25F : 0.17F; }

inline NVGcolor rgb(Color color, std::uint8_t alpha = 0xffU)
{
    const auto value = static_cast<std::uint32_t>(color);
    return nvgRGBA(static_cast<unsigned char>((value >> 16U) & 0xffU),
                   static_cast<unsigned char>((value >> 8U) & 0xffU),
                   static_cast<unsigned char>(value & 0xffU), alpha);
}

inline const NVGcolor transparent = rgb(Color::black, 0U);

}  // namespace palette
