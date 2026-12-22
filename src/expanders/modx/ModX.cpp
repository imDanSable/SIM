#include "ModX.hpp"

#include <algorithm>

void ModX::onPortChange(const PortChangeEvent& event)
{
    if (event.type != Port::INPUT || event.portId < 0 || event.portId >= INPUTS_LEN) { return; }
    connected_[event.portId] = event.connecting;
    connectionKnown_[event.portId] = true;
}

void ModX::initializeConnections() noexcept
{
    for (int input = 0; input < INPUTS_LEN; ++input) {
        if (connectionKnown_[input]) { continue; }
        connected_[input] = inputs[input].isConnected();
        connectionKnown_[input] = true;
    }
}

float ModX::stepVoltage(int inputId, int step) noexcept
{
    auto& input = inputs[inputId];
    if (!widthKnown_[inputId]) {
        widths_[inputId] = input.getChannels();
        widthKnown_[inputId] = true;
    }
    const int channels = widths_[inputId];
    if (channels <= 0 || (channels != 1 && step >= channels)) { return 0.0F; }
    return input.getVoltage(channels == 1 ? 0 : step);
}

int ModX::acquireRepetitions(int step) noexcept
{
    if (!widthKnown_[INPUT_REPS]) {
        widths_[INPUT_REPS] = inputs[INPUT_REPS].getChannels();
        widthKnown_[INPUT_REPS] = true;
    }
    const int channels = widths_[INPUT_REPS];
    if (channels <= 0 || (channels != 1 && step >= channels)) { return 1; }
    const int channel = channels == 1 ? 0 : step;
    const auto bit = static_cast<std::uint16_t>(1U << channel);
    if ((repetitionsKnown_ & bit) == 0) {
        const float voltage = std::clamp(inputs[INPUT_REPS].getVoltage(channel), 0.0F, 10.0F);
        repetitions_[channel] = std::clamp(static_cast<int>(voltage * 1.6F), 1, 16);
        repetitionsKnown_ |= bit;
    }
    return repetitions_[channel];
}

float ModX::amount(int paramId, int inputId, int step) noexcept
{
    float value = params[paramId].getValue();
    if (connected_[inputId]) {
        value *= std::clamp(stepVoltage(inputId, step), 0.0F, 10.0F) * 0.1F;
    }
    return value;
}

void ModX::acquireRepetitionControls(Step& result, int step) noexcept
{
    if (!connected_[INPUT_REPS]) { return; }
    result.repetitions = acquireRepetitions(step);
    if (!repetitionDurationKnown_) {
        repetitionDuration_ = params[PARAM_REP_DUR].getValue();
        repetitionDurationKnown_ = true;
    }
    result.repetitionDuration = repetitionDuration_;
}

ModX::Step ModX::acquireStep(int step, bool mainDue, bool gateDue) noexcept
{
    step %= 16;
    initializeConnections();
    Step result;
    if (mainDue) {
        result.probability = amount(PARAM_PROB, INPUT_PROB, step);
        result.glideTime = amount(PARAM_GLIDE_TIME, INPUT_GLIDE, step);
        result.glideShape = params[PARAM_GLIDE_SHAPE].getValue();
    }
    if (gateDue) { acquireRepetitionControls(result, step); }
    return result;
}

ModX::Step ModX::acquireGateStep(int step) noexcept
{
    step %= 16;
    Step result;
    result.probability = amount(PARAM_PROB, INPUT_PROB, step);
    result.glideTime = amount(PARAM_GLIDE_TIME, INPUT_GLIDE, step);
    acquireRepetitionControls(result, step);
    return result;
}
