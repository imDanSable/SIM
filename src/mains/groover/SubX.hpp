#pragma once

#include "../../topology/Connectable.hpp"

#include <array>
#include <cstdint>

class GrooverObservation;

struct SubX : Connectable {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::SubX;

    enum ParamId { PARAMS_LEN };
    enum InputId {
        INPUT_BEATS_CV,
        INPUT_BARS_CV,
        INPUT_RATE_CV,
        INPUT_TUPLET_COUNT_CV,
        INPUT_RATCHET_COUNT_CV,
        INPUTS_LEN
    };
    enum OutputId { OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    SubX();

    void process(const ProcessArgs&) override {}

    void onPortChange(const PortChangeEvent& event) override
    {
        if (event.type != Port::INPUT) { return; }
        connected_[static_cast<std::size_t>(event.portId)] = event.connecting;
        noteMainStructure();
    }

   private:
    friend class GrooverObservation;
    [[nodiscard]] bool connected(int input) const noexcept
    { return connected_[static_cast<std::size_t>(input)]; }
    [[nodiscard]] float voltage(int input, int voice) noexcept
    { return inputs[input].getPolyVoltage(static_cast<std::uint8_t>(voice)); }

    std::array<bool, INPUTS_LEN> connected_{};
};
