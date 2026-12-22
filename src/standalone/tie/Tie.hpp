#pragma once

#include "../../plugin.hpp"

#include <array>
#include <cmath>

namespace tie {

inline float clamp(float value, float low, float high)
{ return value < low ? low : value > high ? high : value; }

struct Glide {
    void moveTo(float target, float duration, float curve)
    {
        active_ = duration > 0.0F;
        time_ = duration;
        from_ = value_;
        to_ = target;
        progress_ = 0.0F;
        shape_ = clamp(curve, -0.99F, 0.99F);
        exponent_ = shape_ > 0.0F ? 1.0F - shape_ : -(1.0F + shape_);
        if (!active_) { value_ = target; }
    }

    float process(float sampleTime)
    {
        if (!active_) { return value_; }
        progress_ = clamp(progress_ + sampleTime / time_, 0.0F, 1.0F);
        float shaped = progress_;
        if (shape_ < -0.005F) { shaped = 1.0F - std::pow(1.0F - progress_, -exponent_); }
        else if (shape_ > 0.005F) {
            shaped = std::pow(progress_, exponent_);
        }
        if (progress_ >= 1.0F) { active_ = false; }
        value_ = from_ + (to_ - from_) * clamp(shaped, 0.0F, 1.0F);
        return value_;
    }

    float target() const
    { return to_; }
    bool isActive() const
    { return active_; }

   private:
    bool active_ = false;
    float time_ = 0.0F;
    float from_ = 0.0F;
    float to_ = 0.0F;
    float value_ = 0.0F;
    float progress_ = 0.0F;
    float shape_ = 0.0F;
    float exponent_ = 1.0F;
};

}  // namespace tie

struct Tie : Module {
    enum ParamId {
        PARAM_GLIDE_TIME,
        PARAM_UNUSED_BIAS,
        PARAM_SHAPE,
        PARAM_SAMPLE_DELAY,
        PARAMS_LEN
    };
    enum InputId { INPUT_GLIDE_TIME_CV, INPUT_VOCT, INPUT_GATE, INPUTS_LEN };
    enum OutputId { OUTPUT_VOCT, OUTPUT_ACTIVE, OUTPUT_GATE, OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    Tie()
    {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configParam(PARAM_GLIDE_TIME, 0.0F, 1.0F, 0.1F, "Glide time", " seconds");
        configParam(PARAM_UNUSED_BIAS, 0.0F, 1.0F, 0.0F, "Unused");
        configParam(PARAM_SHAPE, -1.0F, 1.0F, 0.0F, "Response curve");
        configParam(PARAM_SAMPLE_DELAY, 0.0F, 8.0F, 1.0F, "Sample delay for gate out", " samples")
            ->snapEnabled = true;
        configInput(INPUT_VOCT, "V/Oct");
        configInput(INPUT_GATE, "Gate");
        configInput(INPUT_GLIDE_TIME_CV, "Glide time CV");
        configOutput(OUTPUT_VOCT, "V/Oct");
        configOutput(OUTPUT_ACTIVE, "Active");
        configOutput(OUTPUT_GATE, "Gate");
        configBypass(INPUT_VOCT, OUTPUT_VOCT);
    }

    void process(const ProcessArgs& args) override;

   private:
    static constexpr int kMaxGateDelay = 8;
    std::array<tie::Glide, PORT_MAX_CHANNELS> glides_;
    std::array<bool, PORT_MAX_CHANNELS> gateHigh_{};
    std::array<std::array<float, kMaxGateDelay + 1>, PORT_MAX_CHANNELS> gateBuffers_{};
    std::array<int, PORT_MAX_CHANNELS> gateWrite_{};
    std::array<int, PORT_MAX_CHANNELS> gateFill_{};
    int lastDelay_ = -1;

    void resetDelay();
    float delayGate(int channel, float value, int delay);
};
