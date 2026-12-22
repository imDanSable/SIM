#pragma once

#include "../../helpers/CurrentStep.hpp"
#include "../../topology/Connectable.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

struct GaitX : Connectable, CurrentStep {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::GaitX;

    enum ParamId { PARAMS_LEN };
    enum InputId { INPUTS_LEN };
    enum OutputId { OUTPUT_EOC, OUTPUT_PHI, OUTPUT_STEP, OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };
    GaitX() : Connectable(kNodeIdentity)
    {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configOutput(OUTPUT_EOC, "End of Cycle");
        configOutput(OUTPUT_PHI, "Step Phase");
        configOutput(OUTPUT_STEP, "Current Step");
    }

    void process(const ProcessArgs& args) override
    { (void)args; }

    void onAdd(const AddEvent& event) override;
    void onPortChange(const PortChangeEvent& event) override;
    json_t* dataToJson() override;
    void dataFromJson(json_t* root) override;

    [[nodiscard]] std::uint8_t connectedOutputMask() const noexcept
    { return connectedOutputMask_; }
    [[nodiscard]] static constexpr float stepPhaseVoltage(float elapsed, float period) noexcept
    { return period > 0.0F ? 10.0F * std::min(elapsed / period, 1.0F) : 0.0F; }
    [[nodiscard]] int outputChannels(OutputId output) noexcept;
    void publishChannels(OutputId output, int channels) noexcept;
    void publishVoltage(OutputId output, int voice, float voltage) noexcept;

   private:
    std::uint8_t connectedOutputMask_ = 0;
    std::array<std::uint8_t, OUTPUTS_LEN> publishedChannels_{1, 1, 1};
};
