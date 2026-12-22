#pragma once

#include <array>

#include "Switch.hpp"

namespace comp {

struct TriColorSwitch : ThemedSwitch<TriColorSwitch, 3> {
    static constexpr std::array<palette::Color, 3> kGlowColors{
        palette::switchGlowYellow, palette::switchGlowBlue, palette::switchGlowPink};

    static constexpr std::array<std::string_view, 3> kFrameNames{
        "SIMHorizontalYellowLightSwitch.svg",
        "SIMHorizontalBlueLightSwitch.svg",
        "SIMHorizontalPinkLightSwitch.svg",
    };
};

struct RoundTriColorSwitch : ThemedSwitch<RoundTriColorSwitch, 3> {
    static constexpr std::array<palette::Color, 3> kGlowColors = TriColorSwitch::kGlowColors;

    static constexpr std::string_view kLightMask = "res/components/SIMRoundLightMask.svg";
    static constexpr float kLightWidth = 8.6F;
    static constexpr float kLightHeight = 8.6F;

    static constexpr std::array<std::string_view, 3> kFrameNames{
        "SIMRoundYellowLightSwitch.svg",
        "SIMRoundBlueLightSwitch.svg",
        "SIMRoundPinkLightSwitch.svg",
    };
};

}  // namespace comp
