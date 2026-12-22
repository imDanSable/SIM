#include "Tie.hpp"

#include "../../helpers/SchmittLevels.hpp"

#include <algorithm>
#include <cmath>

void Tie::resetDelay()
{
    for (auto& buffer : gateBuffers_) {
        buffer.fill(0.0F);
    }
    gateWrite_.fill(0);
    gateFill_.fill(0);
}

float Tie::delayGate(int channel, float value, int delay)
{
    const int length = delay + 1;
    const int write = gateWrite_[channel] % length;
    gateBuffers_[channel][write] = value;
    gateWrite_[channel] = (write + 1) % length;
    gateFill_[channel] = std::min(gateFill_[channel] + 1, length);
    if (gateFill_[channel] <= delay) { return 0.0F; }
    return gateBuffers_[channel][(write - delay + length) % length];
}

void Tie::process(const ProcessArgs& args)
{
    const int channels =
        std::max({1, inputs[INPUT_VOCT].getChannels(), inputs[INPUT_GATE].getChannels(),
                  inputs[INPUT_GLIDE_TIME_CV].getChannels()});
    const int delay = clamp(static_cast<int>(std::round(params[PARAM_SAMPLE_DELAY].getValue())), 0,
                            kMaxGateDelay);
    if (delay != lastDelay_) {
        resetDelay();
        lastDelay_ = delay;
    }
    if (!inputs[INPUT_VOCT].isConnected()) {
        outputs[OUTPUT_VOCT].channels = 0;
        outputs[OUTPUT_ACTIVE].channels = 0;
        outputs[OUTPUT_GATE].channels = 0;
        return;
    }
    outputs[OUTPUT_VOCT].setChannels(channels);
    outputs[OUTPUT_ACTIVE].setChannels(channels);
    outputs[OUTPUT_GATE].setChannels(channels);
    if (!inputs[INPUT_GATE].isConnected()) {
        for (int channel = 0; channel < channels; ++channel) {
            outputs[OUTPUT_VOCT].setVoltage(inputs[INPUT_VOCT].getPolyVoltage(channel), channel);
            outputs[OUTPUT_ACTIVE].setVoltage(0.0F, channel);
            outputs[OUTPUT_GATE].setVoltage(0.0F, channel);
        }
        return;
    }
    const bool timeCv = inputs[INPUT_GLIDE_TIME_CV].isConnected();
    const float knob = params[PARAM_GLIDE_TIME].getValue();
    const float shape = params[PARAM_SHAPE].getValue();
    for (int channel = 0; channel < channels; ++channel) {
        const float gate = inputs[INPUT_GATE].getPolyVoltage(channel);
        const float pitch = inputs[INPUT_VOCT].getPolyVoltage(channel);
        const bool wasHigh = gateHigh_[channel];
        const bool high = gate >= helper::kSchmittHigh || (wasHigh && gate > helper::kSchmittLow);
        gateHigh_[channel] = high;
        tie::Glide& glide = glides_[channel];
        if (pitch != glide.target() || (high && !wasHigh)) {
            float duration = high && wasHigh ? knob : 0.0F;
            if (timeCv) {
                duration *=
                    clamp(inputs[INPUT_GLIDE_TIME_CV].getPolyVoltage(channel), 0.0F, 10.0F) / 10.0F;
            }
            glide.moveTo(pitch, duration, shape);
        }
        outputs[OUTPUT_VOCT].setVoltage(glide.process(args.sampleTime), channel);
        outputs[OUTPUT_ACTIVE].setVoltage(glide.isActive() ? 10.0F : 0.0F, channel);
        outputs[OUTPUT_GATE].setVoltage(delayGate(channel, gate, delay), channel);
    }
}
