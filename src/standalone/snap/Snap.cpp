#include "Snap.hpp"

#include "../../helpers/ControlRate.hpp"
#include "../../helpers/RatioEdit.hpp"

#include <algorithm>

Snap::Snap()
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configParam(PARAM_ON_NUM, 1.0F, 16.0F, 1.0F, "Gate on numerator")->snapEnabled = true;
    configParam(PARAM_ON_DEN, 1.0F, 16.0F, 8.0F, "Gate on denominator")->snapEnabled = true;
    configParam(PARAM_LENGTH_NUM, 1.0F, 16.0F, 1.0F, "Duration numerator")->snapEnabled = true;
    configParam(PARAM_LENGTH_DEN, 1.0F, 16.0F, 16.0F, "Duration denominator")->snapEnabled = true;
    configInput(INPUT_CLOCK, "Clock");
    configInput(INPUT_IN, "Trig");
    configInput(INPUT_ON_NUM_CV, "Gate on numerator CV");
    configInput(INPUT_ON_DEN_CV, "Gate on denominator CV");
    configInput(INPUT_LENGTH_NUM_CV, "Duration numerator CV");
    configInput(INPUT_LENGTH_DEN_CV, "Duration denominator CV");
    configParam(PARAM_STRENGTH, 0.0F, 1.0F, 1.0F, "Strength", "%", 0.0F, 100.0F);
    configInput(INPUT_STRENGTH_CV, "Strength CV");
    configButton(PARAM_RESET_BUTTON, "Reset");
    configInput(INPUT_RESET, "Reset");
    configOutput(OUTPUT_OUT, "Out");
}

void Snap::process(const ProcessArgs& args)
{
    auto& clock = inputs[INPUT_CLOCK];
    auto& in = inputs[INPUT_IN];
    auto& out = outputs[OUTPUT_OUT];
    const int channels = std::max({1, clock.getChannels(), in.getChannels()});
    if (channels != channels_) [[unlikely]] { reinit(PUBLISH_OUTPUT); }
    if (!clockConnected_) { return; }
    if (controlTick(controlCounter_)) [[unlikely]] { control(); }
    if (resetConnected_ && reset_.edge(inputs[INPUT_RESET])) [[unlikely]] { core_.realign(); }
    core_.process(clock, inputDemanded_ ? in : unpatched_, out, channels, args.sampleTime);
}

void Snap::control() noexcept
{
    if (resetButton_.process(params[PARAM_RESET_BUTTON].getValue() > 0.5F)) { core_.realign(); }
    core_.configure({helper::ratioCv(*this, PARAM_ON_NUM, INPUT_ON_NUM_CV, 0).value(),
                     helper::ratioCv(*this, PARAM_ON_DEN, INPUT_ON_DEN_CV, 0).value()},
                    {helper::ratioCv(*this, PARAM_LENGTH_NUM, INPUT_LENGTH_NUM_CV, 0).value(),
                     helper::ratioCv(*this, PARAM_LENGTH_DEN, INPUT_LENGTH_DEN_CV, 0).value()},
                    lengthMode_,
                    helper::ratioCv(*this, PARAM_STRENGTH, INPUT_STRENGTH_CV, 0).sum());
}

void Snap::reinit(unsigned parts) noexcept
{
    clockConnected_ = inputs[INPUT_CLOCK].isConnected();
    inputDemanded_ = inputs[INPUT_IN].isConnected() && outputs[OUTPUT_OUT].isConnected();
    resetConnected_ = inputs[INPUT_RESET].isConnected();
    if ((parts & RESET_CLOCK) != 0U) { core_.clear(); }
    if ((parts & PUBLISH_OUTPUT) != 0U) {
        channels_ =
            std::max({1, inputs[INPUT_CLOCK].getChannels(), inputs[INPUT_IN].getChannels()});
        outputs[OUTPUT_OUT].setChannels(channels_);
        core_.publish(outputs[OUTPUT_OUT]);
    }
}

void Snap::onPortChange(const PortChangeEvent& event)
{
    unsigned parts = 0U;
    if (event.type == Port::INPUT && event.portId == INPUT_CLOCK && !event.connecting) {
        parts = RESET_CLOCK | PUBLISH_OUTPUT;
    }
    else if (event.type == Port::OUTPUT && event.connecting) {
        parts = PUBLISH_OUTPUT;
    }
    reinit(parts);
}

void Snap::onReset(const ResetEvent& event)
{
    Module::onReset(event);
    reinit(RESET_CLOCK | PUBLISH_OUTPUT);
}

void Snap::onUnBypass(const UnBypassEvent&)
{ reinit(RESET_CLOCK | PUBLISH_OUTPUT); }

json_t* Snap::dataToJson()
{
    json_t* rootJ = json_object();
    json_object_set_new(rootJ, "lengthMode", json_integer(static_cast<int>(lengthMode_)));
    return rootJ;
}

void Snap::dataFromJson(json_t* rootJ)
{
    const json_t* modeJ = json_object_get(rootJ, "lengthMode");
    lengthMode_ = json_integer_value(modeJ) == static_cast<int>(snap::LengthMode::Clock)
                      ? snap::LengthMode::Clock
                      : snap::LengthMode::GateStart;
}
