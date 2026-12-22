#pragma once

#include "../../topology/Connectable.hpp"

#include <algorithm>
#include <cmath>

class PhiObservation;

struct ModX : Connectable {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::ModX;

    enum ParamId { PARAM_REP_DUR, PARAM_GLIDE_TIME, PARAM_GLIDE_SHAPE, PARAM_PROB, PARAMS_LEN };
    enum InputId { INPUT_PROB, INPUT_REPS, INPUT_GLIDE, INPUTS_LEN };
    enum OutputId { OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    ModX() : Connectable(kNodeIdentity)
    {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configInput(INPUT_PROB, "Randomness");
        configParam(PARAM_PROB, 0.F, 1.F, 0.F, "Randomness", "%", 0.F, 100.F);
        configInput(INPUT_REPS, "Repetitions");
        configParam(PARAM_REP_DUR, 0.F, 1.F, 0.5F, "Repetition duration", "%", 0.F, 100.F);
        configInput(INPUT_GLIDE, "Glides");
        configParam(PARAM_GLIDE_TIME, 0.F, 1.F, 0.F, "Glide time", "%", 0.F, 100.F);
        configParam(PARAM_GLIDE_SHAPE, -1.F, 1.F, 0.F, "Glide shape", "");
    }

    void process(const ProcessArgs& args) override
    { (void)args; }

    void onPortChange(const PortChangeEvent& event) override;

    struct Step {
        float probability = 0.0F;
        int repetitions = 1;
        float repetitionDuration = 0.5F;
        float glideTime = 0.0F;
        float glideShape = 0.0F;
    };

    [[nodiscard]] static bool repetitionOpen(const Step& controls, float progress) noexcept
    {
        const float scaled = progress * static_cast<float>(controls.repetitions);
        return scaled - std::floor(scaled) < std::max(controls.repetitionDuration, 0.001F);
    }

   private:
    [[nodiscard]] Step acquireStep(int step, bool mainDue, bool gateDue) noexcept;
    [[nodiscard]] Step acquireGateStep(int step) noexcept;
    [[nodiscard]] float amount(int paramId, int inputId, int step) noexcept;
    void acquireRepetitionControls(Step& result, int step) noexcept;
    void beginStep() noexcept
    {
        widthKnown_[0] = widthKnown_[1] = widthKnown_[2] = false;
        repetitionsKnown_ = 0;
        repetitionDurationKnown_ = false;
    }
    [[nodiscard]] float stepVoltage(int inputId, int step) noexcept;
    [[nodiscard]] int acquireRepetitions(int step) noexcept;
    void initializeConnections() noexcept;

    bool connected_[INPUTS_LEN]{};
    bool connectionKnown_[INPUTS_LEN]{};
    bool widthKnown_[INPUTS_LEN]{};
    int widths_[INPUTS_LEN]{};
    int repetitions_[16]{};
    std::uint16_t repetitionsKnown_ = 0;
    float repetitionDuration_ = 0.5F;
    bool repetitionDurationKnown_ = false;

    friend class PhiObservation;
    friend class SpikeObservation;
};
