#pragma once

#include "Knob.hpp"
#include "Port.hpp"
#include "WidgetConstants.hpp"

namespace comp {

struct ResetButton : rack::VCVLightButton<rack::MediumSimpleLight<rack::WhiteLight>> {
    void onChange(const ChangeEvent& event) override
    {
        LightButton::onChange(event);
        if (module == nullptr) { return; }
        getLight()->getLight(0)->setBrightness(getParamQuantity()->getValue());
    }
};

inline float addResetStrength(rack::app::ModuleWidget* widget,
                              int resetInputId,
                              int resetButtonId,
                              int resetLightId,
                              int strengthParamId,
                              int strengthInputId)
{
    using rack::math::Vec;
    using sim_widget::kHp;
    const float y = sim_widget::kJackyStart + sim_widget::kJackyNtxt;
    const float lowY = y + sim_widget::kJackySpace;
    auto* module = widget->module;

    auto* reset = rack::createInputCentered<Port>(Vec(kHp, y), module, resetInputId);
    reset->setTitle("reset");
    reset->setTitleOffset(-3.0F);
    widget->addInput(reset);
    widget->addParam(rack::createLightParamCentered<ResetButton>(Vec(kHp, lowY), module,
                                                                 resetButtonId, resetLightId));

    auto* strength = rack::createParamCentered<Knob>(Vec(3.0F * kHp, y), module, strengthParamId);
    strength->setTitle("str.");
    widget->addParam(strength);
    widget->addInput(
        rack::createInputCentered<Port>(Vec(3.0F * kHp, lowY), module, strengthInputId));
    return lowY;
}

}  // namespace comp
