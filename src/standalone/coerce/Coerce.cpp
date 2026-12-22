#include "Coerce.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace {

void processCoerce(Coerce& module, std::span<const std::array<int, 2>> rows)
{
    const int ports = static_cast<int>(module.outputs.size());
    const bool octaveFold = module.restrictMethod == Coerce::RestrictMethod::OctaveFold;
    for (const auto [index, selectionPort] : rows) {
        auto& signal = module.inputs[ports + index];
        auto& output = module.outputs[index];

        const int channels = signal.getChannels();
        output.setChannels(channels);

        if (selectionPort < 0) {
            signal.readVoltages(output.getVoltages());
            continue;
        }

        auto& selection = module.inputs[selectionPort];
        const int selectionChannels = selection.getChannels();
        std::array<float, PORT_MAX_CHANNELS> selections{};
        selection.readVoltages(selections.data());
        helpers::quantize::quantizeSelectionBuffer(
            std::span<const float>(signal.getVoltages(), static_cast<std::size_t>(channels)),
            std::span<float>(output.getVoltages(), static_cast<std::size_t>(channels)),
            std::span<const float>(selections.data(), static_cast<std::size_t>(selectionChannels)),
            module.roundingMethod, octaveFold);
    }
}

}  // namespace

json_t* Coerce::dataToJson()
{
    json_t* rootJ = json_object();
    json_object_set_new(rootJ, "restrictMethod", json_integer(static_cast<int>(restrictMethod)));
    json_object_set_new(rootJ, "roundingMethod", json_integer(static_cast<int>(roundingMethod)));
    return rootJ;
}

void Coerce::dataFromJson(json_t* rootJ)
{
    if (const json_t* restrictMethodJ = json_object_get(rootJ, "restrictMethod")) {
        restrictMethod = static_cast<RestrictMethod>(json_integer_value(restrictMethodJ));
    }
    if (const json_t* roundingMethodJ = json_object_get(rootJ, "roundingMethod")) {
        roundingMethod =
            static_cast<helpers::quantize::Direction>(json_integer_value(roundingMethodJ));
    }
}

void Coerce::onReset(const ResetEvent& e)
{
    Module::onReset(e);
    restrictMethod = RestrictMethod::OctaveFold;
    roundingMethod = helpers::quantize::Direction::Closest;
}

void Coerce::onPortChange(const PortChangeEvent& e)
{
    const int ports = static_cast<int>(outputs.size());
    if (e.type == Port::INPUT && !e.connecting && e.portId >= ports && e.portId < ports * 2) {
        auto& output = outputs[e.portId - ports];
        output.setChannels(0);
        std::fill_n(output.getVoltages(), PORT_MAX_CHANNELS, 0.0F);
    }
    triggerConnected_ = inputs[ports * 2].isConnected();
    rowCount_ = 0;
    int selection = -1;
    for (int index = 0; index < ports; ++index) {
        if (inputs[index].isConnected()) { selection = index; }
        if (inputs[ports + index].isConnected() && outputs[index].isConnected()) {
            rows_[rowCount_++] = {index, selection};
        }
    }
}

void Coerce::onUnBypass(const UnBypassEvent& e)
{
    Module::onUnBypass(e);
    if (triggerConnected_) { processCoerce(*this, {rows_.data(), rowCount_}); }
}

void Coerce::process(const ProcessArgs&)
{
    if (triggerConnected_) { sampleAndHold(); }
    else {
        trackAndHold();
    }
}

void Coerce::sampleAndHold()
{
    if (!trigger_.process(inputs.back().getVoltage())) { return; }
    processCoerce(*this, {rows_.data(), rowCount_});
}

void Coerce::trackAndHold()
{ processCoerce(*this, {rows_.data(), rowCount_}); }

Coerce1::Coerce1()
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configInput(IN1_INPUT, "1");
    configInput(SELECTIONS1_INPUT, "Quantize 1");
    configInput(TRIGGER_INPUT, "Trigger");
    configOutput(OUT1_OUTPUT, "1");
    configBypass(IN1_INPUT, OUT1_OUTPUT);
    onReset({});
}

Coerce6::Coerce6()
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configInput(TRIGGER_INPUT, "Trigger");
    for (int i = 0; i < 6; ++i) {
        configInput(IN1_INPUT + i, string::f("%d", i + 1));
        configInput(SELECTIONS1_INPUT + i, string::f("Quantize %d", i + 1));
        configOutput(OUT1_OUTPUT + i, string::f("%d", i + 1));
        configBypass(IN1_INPUT + i, OUT1_OUTPUT + i);
    }
    onReset({});
}
