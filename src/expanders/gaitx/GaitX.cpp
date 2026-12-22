#include "GaitX.hpp"

#include <algorithm>

void GaitX::onAdd(const AddEvent& event)
{
    connectedOutputMask_ = 0;
    for (int output = 0; output < OUTPUTS_LEN; ++output) {
        if (outputs[output].isConnected()) { connectedOutputMask_ |= 1U << output; }
    }
    Connectable::onAdd(event);
}

void GaitX::onPortChange(const PortChangeEvent& event)
{
    if (event.type != Port::OUTPUT || event.portId < 0 || event.portId >= OUTPUTS_LEN) { return; }
    const auto bit = static_cast<std::uint8_t>(1U << event.portId);
    if (event.connecting) {
        connectedOutputMask_ |= bit;
        publishChannels(static_cast<OutputId>(event.portId),
                        publishedChannels_[static_cast<std::size_t>(event.portId)]);
    }
    else {
        connectedOutputMask_ &= static_cast<std::uint8_t>(~bit);
    }
    noteMainStructure();
}

json_t* GaitX::dataToJson()
{
    json_t* root = json_object();
    saveCurrentStep(root);
    return root;
}

void GaitX::dataFromJson(json_t* root)
{
    const json_t* value = json_object_get(root, kCurrentStepKey);
    loadCurrentStep(value != nullptr ? value : json_object_get(root, "stepOutputVoltageMode"));
}

int GaitX::outputChannels(OutputId output) noexcept
{ return outputs[output].getChannels(); }

void GaitX::publishChannels(OutputId output, int channels) noexcept
{
    outputs[output].setChannels(channels);
    publishedChannels_[output] = static_cast<std::uint8_t>(std::max(channels, 1));
}

void GaitX::publishVoltage(OutputId output, int voice, float voltage) noexcept
{ outputs[output].setVoltage(voltage, voice); }
