#pragma once

#include <array>
#include <string_view>

#include "Switch.hpp"

namespace comp {

template <typename Derived, std::size_t N>
struct VerticalSwitch : ThemedSwitch<Derived, N> {
    std::array<std::string_view, N> labels{};
    std::shared_ptr<rack::window::Font> labelsFont;

    VerticalSwitch()
    { this->shadow->opacity = 0.0F; }

    void draw(const rack::widget::Widget::DrawArgs& args) override
    {
        ThemedSwitch<Derived, N>::draw(args);
        drawPositionLabels(args.vg);
    }

   private:
    static constexpr float kPad = 0.84F;
    static constexpr float kSliderH = 6.72F;
    static constexpr float kStep = 8.4625F;
    static constexpr float kLabelGap = 2.0F;

    void drawPositionLabels(NVGcontext* vg)
    {
        for (std::size_t i = 0; i < labels.size(); ++i) {
            if (labels[i].empty()) { continue; }
            const float x = this->box.size.x + kLabelGap;
            const float y = kPad + (static_cast<float>(N - 1 - i) * kStep) + (kSliderH * 0.5F);
            drawSwitchLabel(vg, labels[i], x, y, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, labelsFont);
        }
    }
};

struct FiveSwitch : VerticalSwitch<FiveSwitch, 5> {
    static constexpr std::array<std::string_view, 5> kFrameNames{
        "SIMCKSSFive_0.svg", "SIMCKSSFive_1.svg", "SIMCKSSFive_2.svg",
        "SIMCKSSFive_3.svg", "SIMCKSSFive_4.svg",
    };
};

struct SixSwitch : VerticalSwitch<SixSwitch, 6> {
    static constexpr std::array<std::string_view, 6> kFrameNames{
        "SIMCKSSSix_0.svg", "SIMCKSSSix_1.svg", "SIMCKSSSix_2.svg",
        "SIMCKSSSix_3.svg", "SIMCKSSSix_4.svg", "SIMCKSSSix_5.svg",
    };
};

}  // namespace comp
