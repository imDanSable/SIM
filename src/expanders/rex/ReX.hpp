#pragma once

#include <array>
#include <cmath>
#include <optional>

#include "../../topology/Connectable.hpp"
#include "../../topology/ReXWindow.hpp"
#include "../../topology/StepCountWidget.hpp"

class EndpointObservation;

struct ReXGateQuantity : rack::engine::ParamQuantity {
    int lowest = 0;
    int domain = chain_ui::kDefaultStepCount;

    [[nodiscard]] int gate()
    { return topology::rexGate(domain, getValue(), 0, 0); }

    [[nodiscard]] float pointsAt(int gate) const
    { return static_cast<float>(gate) / static_cast<float>(domain - 1); }

    [[nodiscard]] float pointed()
    { return pointsAt(gate()); }

    float getDisplayValue() override
    { return static_cast<float>(gate() + 1); }

    void setDisplayValue(float displayValue) override
    {
        const float shown = std::round(displayValue);
        setValue(topology::rexPosition(domain, lowest == 0 ? shown - 1.0F : shown, lowest));
    }
};

struct ReX : Connectable {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::ReX;
    enum ParamId { PARAM_START, PARAM_LENGTH, PARAMS_LEN };
    enum InputId {
        INPUT_START,
        INPUT_LENGTH,
        INPUT_START_PLUS,
        INPUT_START_MINUS,
        INPUT_LENGTH_PLUS,
        INPUT_LENGTH_MINUS,
        INPUT_RESET,
        INPUTS_LEN
    };
    enum OutputId { OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    ReX();
    void onPortChange(const PortChangeEvent& event) override;
    void onReset(const ResetEvent& event) override
    {
        Connectable::onReset(event);
        nudges_ = {};
    }
    void fromJson(json_t* rootJ) override;
    json_t* dataToJson() override;
    void process(const ProcessArgs& args) override
    { (void)args; }

    [[nodiscard]] std::optional<float> nudgedKnob(int paramId, float value) const
    {
        const int nudge = nudges_[static_cast<std::size_t>(paramId)];
        if (nudge == 0 || inputs[INPUT_START + paramId].channels != 0) { return std::nullopt; }
        const auto* quantity = static_cast<const ReXGateQuantity*>(paramQuantities[paramId]);
        return quantity->pointsAt(topology::rexGate(quantity->domain, value, 0, nudge));
    }

   private:
    [[nodiscard]] topology::ReXControls acquireControls(int voice, bool panelDue);
    [[nodiscard]] bool readTriggers() noexcept;
    [[nodiscard]] float readKnob(int paramId) noexcept
    { return params[paramId].getValue(); }

    void initializeConnectionState() noexcept;

    bool startConnected_ = false;
    bool lengthConnected_ = false;
    bool startConnectionKnown_ = false;
    bool lengthConnectionKnown_ = false;
    float panelStart_ = 0.0F;
    float panelLength_ = 1.0F;
    bool panelStartValid_ = false;
    bool panelLengthValid_ = false;
    unsigned triggerJacks_ = 0;
    std::array<rack::dsp::SchmittTrigger, INPUTS_LEN - INPUT_START_PLUS> triggers_{};
    std::array<int, PARAMS_LEN> nudges_{};
    static constexpr int kNudgeTurn = 192;

    friend class EndpointObservation;
};
