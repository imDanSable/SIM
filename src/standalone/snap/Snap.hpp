#pragma once

#include "../../helpers/ResetDetector.hpp"
#include "../../plugin.hpp"
#include "SnapCore.hpp"

#include <cstdint>

struct Snap : Module {
    enum ParamId {
        PARAM_ON_NUM,
        PARAM_ON_DEN,
        PARAM_LENGTH_NUM,
        PARAM_LENGTH_DEN,
        PARAM_STRENGTH,
        PARAM_RESET_BUTTON,
        PARAMS_LEN
    };
    enum InputId {
        INPUT_CLOCK,
        INPUT_IN,
        INPUT_ON_NUM_CV,
        INPUT_ON_DEN_CV,
        INPUT_LENGTH_NUM_CV,
        INPUT_LENGTH_DEN_CV,
        INPUT_STRENGTH_CV,
        INPUT_RESET,
        INPUTS_LEN
    };
    enum OutputId { OUTPUT_OUT, OUTPUTS_LEN };
    enum LightId { LIGHT_RESET, LIGHTS_LEN };

    Snap();
    void process(const ProcessArgs& args) override;
    void onPortChange(const PortChangeEvent& event) override;
    void onReset(const ResetEvent& event) override;
    void onUnBypass(const UnBypassEvent& event) override;
    json_t* dataToJson() override;
    void dataFromJson(json_t* rootJ) override;

    [[nodiscard]] snap::LengthMode lengthMode() const noexcept
    { return lengthMode_; }
    void setLengthMode(snap::LengthMode mode) noexcept
    { lengthMode_ = mode; }

   private:
    void control() noexcept;
    enum ReinitPart : unsigned { RESET_CLOCK = 1U, PUBLISH_OUTPUT = 2U };
    void reinit(unsigned parts) noexcept;

    SnapCore core_;
    Input unpatched_;
    int channels_ = 0;
    bool clockConnected_ = false;
    bool inputDemanded_ = false;
    bool resetConnected_ = false;
    helper::ResetDetector reset_;
    rack::dsp::BooleanTrigger resetButton_;
    snap::LengthMode lengthMode_ = snap::LengthMode::GateStart;
    std::uint32_t controlCounter_ = ~0U;
};

extern rack::Model* modelSnap;
