#pragma once

#include "ModeSwitch.hpp"
#include "VerticalSwitch.hpp"
#include "WidgetConstants.hpp"

namespace comp {

template <typename Magnitude = FiveSwitch,
          typename Bipolar = RoundModeSwitch,
          typename ModuleWidget>
void addVoltageControls(ModuleWidget& widget,
                        rack::Module* module,
                        int magnitudeParam,
                        int bipolarParam)
{
    const float x = ::sim_widget::kHp - 3.0F;
    auto* magnitude = rack::createParamCentered<Magnitude>(
        rack::math::Vec(x, ::sim_widget::kLowRow + 2.0F), module, magnitudeParam);
    magnitude->labels = {"1", "2", "3", "5", "10"};
    widget.addParam(magnitude);

    auto* bipolar = rack::createParamCentered<Bipolar>(
        rack::math::Vec(x, ::sim_widget::kLowRow + ::sim_widget::kJackySpace + 8.0F), module,
        bipolarParam);
    bipolar->setTitle("±", LabelSide::Right, fontSemiBold(), kSwitchLabelSizeMm * 1.5F);
    bipolar->titleGap = 2.0F;
    widget.addParam(bipolar);
}

}  // namespace comp
