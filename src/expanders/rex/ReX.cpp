#include "ReX.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>

#include "../../helpers/SchmittLevels.hpp"

ReX::ReX() : Connectable(kNodeIdentity)
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configParam<ReXGateQuantity>(PARAM_START, 0.0F, 1.0F, 0.0F, "Start");
    configParam<ReXGateQuantity>(PARAM_LENGTH, 0.0F, 1.0F, 1.0F, "Length")->lowest = 1;
    configInput(INPUT_START, "Start");
    configInput(INPUT_LENGTH, "Length");
    configInput(INPUT_START_PLUS, "Start increment");
    configInput(INPUT_START_MINUS, "Start decrement");
    configInput(INPUT_LENGTH_PLUS, "Length increment");
    configInput(INPUT_LENGTH_MINUS, "Length decrement");
    configInput(INPUT_RESET, "Reset");
}

void ReX::fromJson(json_t* rootJ)
{
    Connectable::fromJson(rootJ);
    if (json_object_get(json_object_get(rootJ, "data"), "positions") != nullptr) { return; }
    std::size_t index = 0;
    json_t* paramJ = nullptr;
    json_array_foreach(json_object_get(rootJ, "params"), index, paramJ)
    {
        const auto paramId = json_integer_value(json_object_get(paramJ, "id"));
        if (paramId != PARAM_START && paramId != PARAM_LENGTH) { continue; }
        const auto gate = static_cast<float>(json_number_value(json_object_get(paramJ, "value")));
        const int lowest = static_cast<ReXGateQuantity*>(paramQuantities[paramId])->lowest;
        params[paramId].setValue(std::clamp(
            topology::rexPosition(chain_ui::kDefaultStepCount, gate, lowest), 0.0F, 1.0F));
    }
}

json_t* ReX::dataToJson()
{
    json_t* rootJ = json_object();
    json_object_set_new(rootJ, "positions", json_true());
    return rootJ;
}

bool ReX::readTriggers() noexcept
{
    bool counted = false;
    for (unsigned rest = triggerJacks_; rest != 0; rest &= rest - 1U) {
        const int jack = std::countr_zero(rest);
        if (!triggers_[static_cast<std::size_t>(jack)].process(
                inputs[INPUT_START_PLUS + jack].getVoltage(), helper::kSchmittLow,
                helper::kSchmittHigh)) {
            continue;
        }
        counted = true;
        if (INPUT_START_PLUS + jack == INPUT_RESET) { nudges_ = {}; }
        else {
            auto& count = nudges_[static_cast<std::size_t>(jack / 2)];
            count = (count + (jack % 2 == 0 ? 1 : -1)) % kNudgeTurn;
        }
    }
    return counted;
}

void ReX::onPortChange(const PortChangeEvent& event)
{
    if (event.type != Port::INPUT) { return; }
    if (event.portId == INPUT_START) {
        startConnected_ = event.connecting;
        startConnectionKnown_ = true;
        if (!event.connecting) { panelStartValid_ = false; }
    }
    else if (event.portId == INPUT_LENGTH) {
        lengthConnected_ = event.connecting;
        lengthConnectionKnown_ = true;
        if (!event.connecting) { panelLengthValid_ = false; }
    }
    else {
        const unsigned jack = 1U << static_cast<unsigned>(event.portId - INPUT_START_PLUS);
        triggerJacks_ = event.connecting ? triggerJacks_ | jack : triggerJacks_ & ~jack;
    }
    noteMainStructure();
}

void ReX::initializeConnectionState() noexcept
{
    if (!startConnectionKnown_) {
        startConnected_ = inputs[INPUT_START].isConnected();
        startConnectionKnown_ = true;
    }
    if (!lengthConnectionKnown_) {
        lengthConnected_ = inputs[INPUT_LENGTH].isConnected();
        lengthConnectionKnown_ = true;
    }
}

topology::ReXControls ReX::acquireControls(int voice, bool panelDue)
{
    const auto voltage = [voice](Input& input) {
        int channel = 0;
        if (voice > 0) {
            if (voice < input.getChannels()) { channel = voice; }
        }
        return input.getVoltage(channel);
    };
    initializeConnectionState();
    topology::ReXControls out;
    if (startConnected_) { out.start = topology::cvControl(voltage(inputs[INPUT_START])); }
    else {
        if (panelDue || !panelStartValid_) {
            panelStart_ = readKnob(PARAM_START);
            panelStartValid_ = true;
        }
        out.start = panelStart_;
    }
    if (lengthConnected_) { out.length = topology::cvControl(voltage(inputs[INPUT_LENGTH])); }
    else {
        if (panelDue || !panelLengthValid_) {
            panelLength_ = readKnob(PARAM_LENGTH);
            panelLengthValid_ = true;
        }
        out.length = panelLength_;
    }
    return out;
}
