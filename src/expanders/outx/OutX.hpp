#pragma once

#include "../../topology/Connectable.hpp"

struct OutX : Connectable {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::OutX;

    enum ParamId { PARAM_NORMALLED, PARAM_CUT, PARAMS_LEN };
    enum InputId { INPUTS_LEN };
    enum OutputId { ENUMS(OUTPUTS, 16), OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    OutX() : Connectable(kNodeIdentity)
    {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configSwitch(PARAM_NORMALLED, 0.0F, 1.0F, 1.0F, "mode", {"Individual", "Normalled"});
        configSwitch(PARAM_CUT, 0.0F, 1.0F, 0.0F, "mode", {"Copy", "Cut"});
        for (int port = 0; port < OUTPUTS_LEN; ++port) {
            configOutput(OUTPUTS + port, string::f("Out %d", port + 1));
        }
    }

    void process(const ProcessArgs& args) override
    { (void)args; }

    void onAdd(const AddEvent& event) override
    {
        connectedOutputMask_ = 0;
        for (int output = 0; output < OUTPUTS_LEN; ++output) {
            if (outputs[OUTPUTS + output].isConnected()) {
                connectedOutputMask_ |= static_cast<std::uint16_t>(1U << output);
            }
        }
        Connectable::onAdd(event);
    }
    void onPortChange(const PortChangeEvent& event) override
    {
        if (event.type != Port::OUTPUT || event.portId < OUTPUTS || event.portId >= OUTPUTS_LEN) {
            return;
        }
        const auto bit = static_cast<std::uint16_t>(1U << (event.portId - OUTPUTS));
        if (event.connecting) { connectedOutputMask_ |= bit; }
        else {
            connectedOutputMask_ &= static_cast<std::uint16_t>(~bit);
        }
        noteMainStructure();
    }
    [[nodiscard]] std::uint16_t connectedOutputMask() const noexcept
    { return connectedOutputMask_; }

   private:
    std::uint16_t connectedOutputMask_ = 0;
};
