#pragma once

#include "../../plugin.hpp"
#include "../../topology/Connectable.hpp"
#include "../../topology/SequenceLayout.hpp"
#include "BankObservation.hpp"

#include <cstdint>

struct Bank : Main<Bank> {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::Bank;
    static constexpr int kGates = 16;
    enum ParamId { ENUMS(PARAM_GATE, kGates), PARAM_VOLTAGE_MAGNITUDE, PARAM_BIPOLAR, PARAMS_LEN };
    enum InputId { INPUTS_LEN };
    enum OutputId { OUTPUT_MAIN, OUTPUTS_LEN };
    enum LightId { ENUMS(LIGHT_GATE, kGates), LIGHTS_LEN };

    Bank();
    void onPortChange(const PortChangeEvent& event) override;
    void onMembersChange() override
    { observation_.bindChain(layout_); }
    void dataFromJson(json_t* rootJ) override;

    [[nodiscard]] std::uint16_t displayGates() const noexcept
    { return layout_.played; }

   private:
    friend class Main<Bank>;
    void route(const ProcessArgs& args, Notices notices);
    void adoptStructure() noexcept;
    void follow(bool due) noexcept;
    void update(bool due) noexcept;
    bool readControls() noexcept;
    int evaluateSequence(bool due, std::uint16_t& gates) noexcept;
    void publish(std::uint16_t gates, int length) noexcept;

    BankObservation::Controls controls_{};
    BankObservation observation_;
    SequenceLayout layout_{};
};

extern rack::Model* modelBank;

extern template class Main<Bank>;
