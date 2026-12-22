#pragma once

#include <array>

#include "../../comp/Switch.hpp"

namespace comp {

struct SpikeQuattroSwitchWidget : ThemedSwitch<SpikeQuattroSwitchWidget, 4> {
    static constexpr std::array<palette::Color, 4> kGlowColors{
        palette::switchGlowYellow, palette::switchGlowBlue, palette::switchGlowPink,
        palette::switchGlowGreen};

    static constexpr std::array<std::string_view, 4> kFrameNames{
        "SIMHorizontalYellowLightSwitch.svg",
        "SIMHorizontalBlueLightSwitch.svg",
        "SIMHorizontalPinkLightSwitch.svg",
        "SIMHorizontalGreenLightSwitch.svg",
    };
};

struct SpikeVerticalQuattroSwitchWidget : ThemedSwitch<SpikeVerticalQuattroSwitchWidget, 4> {
    static constexpr std::array<palette::Color, 4> kGlowColors{
        palette::switchGlowYellow, palette::switchGlowBlue, palette::switchGlowPink,
        palette::switchGlowGreen};

    static constexpr std::string_view kLightMask = "res/components/SIMVerticalLightMask.svg";
    static constexpr float kLightWidth = 6.5F;
    static constexpr float kLightHeight = 17.25F;

    static constexpr std::array<std::string_view, 4> kFrameNames{
        "SIMVerticalYellowLightSwitch.svg",
        "SIMVerticalBlueLightSwitch.svg",
        "SIMVerticalPinkLightSwitch.svg",
        "SIMVerticalGreenLightSwitch.svg",
    };
};

}  // namespace comp
