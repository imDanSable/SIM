#pragma once

#include <array>

#include "Switch.hpp"

namespace comp {

struct ModeSwitch : ThemedSwitch<ModeSwitch, 2> {
    static constexpr std::array<palette::Color, 2> kGlowColors{palette::switchGlowYellow,
                                                               palette::switchGlowBlue};

    static constexpr std::array<std::string_view, 2> kFrameNames{
        "SIMHorizontalYellowLightSwitch.svg",
        "SIMHorizontalBlueLightSwitch.svg",
    };
};

struct RoundModeSwitch : ThemedSwitch<RoundModeSwitch, 2> {
    static constexpr std::array<palette::Color, 2> kGlowColors{palette::switchGlowYellow,
                                                               palette::switchGlowBlue};

    static constexpr std::string_view kLightMask = "res/components/SIMRoundLightMask.svg";
    static constexpr float kLightWidth = 8.6F;
    static constexpr float kLightHeight = 8.6F;

    static constexpr std::array<std::string_view, 2> kFrameNames{
        "SIMRoundYellowLightSwitch.svg",
        "SIMRoundBlueLightSwitch.svg",
    };
};

}  // namespace comp
