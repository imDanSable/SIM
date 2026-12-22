#pragma once

#include <algorithm>
#include <cstdint>

#include "../theme/Palette.hpp"
#include "Chain.hpp"

namespace chain_ui {

inline constexpr float kCornerHeight = 15.0F;
inline constexpr float kCornerLightSize = 4.0F;

struct Corner {
    float x;
    float width;
    float lightX;
    float lightY;
};

[[nodiscard]] constexpr Corner corner(ChainSide side, float moduleWidth)
{
    const float width = std::min(15.0F, moduleWidth / 2.0F);
    return side == ChainSide::Left ? Corner{0.0F, width, 3.0F, 4.0F}
                                   : Corner{moduleWidth - width, width, width - 7.0F, 4.0F};
}

struct Shade {
    palette::Color color;
    std::uint8_t alpha;
};

[[nodiscard]] constexpr Shade cornerLight(bool connected)
{ return connected ? Shade{palette::Color::blue, 0xffU} : Shade{palette::Color::black, 0U}; }

[[nodiscard]] constexpr Shade cornerRing(ThemeId theme)
{ return {palette::panelText.forTheme(theme), 0x40U}; }

}  // namespace chain_ui
