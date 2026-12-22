#include "Polytail.hpp"

#include "../../helpers/SchmittLevels.hpp"

#include <algorithm>

json_t* Polytail::dataToJson()
{
    json_t* rootJ = json_object();
    json_object_set_new(rootJ, "trackPitchCv", json_boolean(trackPitchCv));
    json_object_set_new(rootJ, "timingTolerance", json_boolean(timingTolerance));
    json_object_set_new(rootJ, "order", json_integer(static_cast<int>(order)));
    return rootJ;
}

void Polytail::dataFromJson(json_t* rootJ)
{
    if (const json_t* trackJ = json_object_get(rootJ, "trackPitchCv")) {
        trackPitchCv = json_boolean_value(trackJ);
    }
    if (const json_t* toleranceJ = json_object_get(rootJ, "timingTolerance")) {
        timingTolerance = json_boolean_value(toleranceJ);
    }
    if (const json_t* orderJ = json_object_get(rootJ, "order")) {
        order = static_cast<Order>(json_integer_value(orderJ));
    }
}

void Polytail::onReset(const ResetEvent& e)
{
    Module::onReset(e);
    trackPitchCv = true;
    timingTolerance = true;
    order = Order::ByVoice;
}

void Polytail::onPortChange(const PortChangeEvent& e)
{
    width_ = 0;
    pitchCv_.count = 0;
    for (int port = 0; port < OUTPUTS_LEN; ++port) {
        if (port != OUTPUT_GATE && outputs[port].isConnected()) {
            pitchCv_.ports[pitchCv_.count++] = port;
        }
    }
}

void Polytail::onUnBypass(const UnBypassEvent& e)
{ width_ = 0; }

void Polytail::process(const ProcessArgs& args)
{
    Input& gate = inputs[INPUT_GATE];
    const int voices = std::max({1, inputs[INPUT_VOCT].getChannels(), gate.getChannels()});
    const int tails = static_cast<int>(params[PARAM_TAILS].getValue());
    const int width = std::min(voices * tails, PORT_MAX_CHANNELS);
    cut = voices * tails > PORT_MAX_CHANNELS;
    const bool byVoice = order == Order::ByVoice;
    const bool tracking = trackPitchCv;
    const bool tolerant = timingTolerance;
    const bool rewind = tracking && tolerant;
    const int followFor = tolerant ? kTolerance + 1 : 1;
    const auto slot = [&](int voice, int tail) {
        return byVoice ? voice * tails + tail : tail * voices + voice;
    };

    if (width != width_) {
        width_ = width;
        for (Output& output : outputs) {
            output.setChannels(width);
        }
    }
    float* gates = outputs[OUTPUT_GATE].getVoltages();
    std::fill_n(gates, PORT_MAX_CHANNELS, 0.0F);
    for (int voice = 0; voice < voices; ++voice) {
        if (slot(voice, 0) >= width) { continue; }
        const auto fits = [&](int tail) { return tail < tails && slot(voice, tail) < width; };
        Voice& state = voices_[voice];
        const float level = gate.getPolyVoltage(voice);
        if (!fits(state.tail)) { state.tail = 0; }
        if (state.gate.process(level, helper::kSchmittLow, helper::kSchmittHigh)) {
            if (rewind) {
                const int ending = slot(voice, state.tail);
                for (int index = 0; index < pitchCv_.count; ++index) {
                    outputs[pitchCv_.ports[index]].setVoltage(state.history[index][historyIndex_],
                                                              ending);
                }
            }
            state.tail = fits(state.tail + 1) ? state.tail + 1 : 0;
            state.followLeft = followFor;
        }
        const int channel = slot(voice, state.tail);
        gates[channel] = level;
        if (tracking || state.followLeft > 0) {
            for (int index = 0; index < pitchCv_.count; ++index) {
                const int port = pitchCv_.ports[index];
                const float value = inputs[port].getPolyVoltage(voice);
                outputs[port].setVoltage(value, channel);
                if (rewind) { state.history[index][historyIndex_] = value; }
            }
        }
        state.followLeft = std::max(state.followLeft - 1, 0);
    }
    historyIndex_ = historyIndex_ + 1 == kHistory ? 0 : historyIndex_ + 1;
}
