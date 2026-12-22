#pragma once

#include "../../helpers/ControlRate.hpp"
#include "../../helpers/SchmittLevels.hpp"
#include "../../plugin.hpp"

#include <array>
#include <cstdint>

struct Spreader : Module {
    enum ParamId { PARAM_CHANNELS, PARAM_MIN, PARAM_MAX, PARAMS_LEN };
    enum InputId { INPUT_IN, INPUT_TRIGGER, INPUT_MIN, INPUT_MAX, INPUTS_LEN };
    enum OutputId { OUTPUT_OUT, OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    Spreader()
    {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        auto* channels = configParam(PARAM_CHANNELS, 1.0F, 16.0F, 16.0F, "Output channels");
        channels->snapEnabled = true;
        channels->randomizeEnabled = false;
        configParam(PARAM_MIN, -10.0F, 10.0F, 0.0F, "Min", " V");
        configParam(PARAM_MAX, -10.0F, 10.0F, 10.0F, "Max", " V");
        configInput(INPUT_IN, "In");
        configInput(INPUT_TRIGGER, "Trigger");
        configInput(INPUT_MIN, "Min CV");
        configInput(INPUT_MAX, "Max CV");
        configOutput(OUTPUT_OUT, "Polyphonic out");
        configBypass(INPUT_IN, OUTPUT_OUT);
    }

    void process(const ProcessArgs&) override
    {
        auto& out = outputs[OUTPUT_OUT];
        if (!out.isConnected()) { return; }
        if (controlTick(controlCounter_)) [[unlikely]] { configure(); }
        auto& trigger = inputs[INPUT_TRIGGER];
        if (trigger.isConnected() &&
            !trigger_.process(trigger.getVoltage(), helper::kSchmittLow, helper::kSchmittHigh)) {
            return;
        }
        if (inputs[INPUT_MIN].isConnected() || inputs[INPUT_MAX].isConnected()) { readBounds(); }
        const float min = min_;
        const float range = range_;
        const float position = (inputs[INPUT_IN].getVoltage() - min) * perRange_;
        for (int c = 0; c < channels_; c += 4) {
            const simd::float_4 u = position + ramp_[c / 4];
            out.setVoltageSimd(min + range * (u - simd::floor(u)), c);
        }
    }

   private:
    void configure() noexcept
    {
        readBounds();
        channels_ =
            clamp(static_cast<int>(params[PARAM_CHANNELS].getValue()), 1, PORT_MAX_CHANNELS);
        outputs[OUTPUT_OUT].setChannels(channels_);
        for (int g = 0; g < 4; ++g) {
            ramp_[g] =
                (simd::float_4(0.0F, 1.0F, 2.0F, 3.0F) + 4.0F * g) / static_cast<float>(channels_);
        }
    }

    void readBounds() noexcept
    {
        min_ = params[PARAM_MIN].getValue() + inputs[INPUT_MIN].getVoltage();
        range_ = params[PARAM_MAX].getValue() + inputs[INPUT_MAX].getVoltage() - min_;
        perRange_ = range_ != 0.0F ? 1.0F / range_ : 0.0F;
    }

    dsp::SchmittTrigger trigger_;
    std::array<simd::float_4, 4> ramp_{};
    float min_ = 0.0F;
    float range_ = 0.0F;
    float perRange_ = 0.0F;
    int channels_ = 0;
    std::uint32_t controlCounter_ = ~0U;
};
