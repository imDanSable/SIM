#pragma once

#include "../../plugin.hpp"

#include <array>
#include <string>

struct Polytail : Module {
    static constexpr int kCvLanes = 8;

    enum ParamId { PARAM_TAILS, PARAMS_LEN };
    enum InputId { INPUT_VOCT, INPUT_GATE, INPUT_CV, INPUTS_LEN = INPUT_CV + kCvLanes };
    enum OutputId { OUTPUT_VOCT, OUTPUT_GATE, OUTPUT_CV, OUTPUTS_LEN = OUTPUT_CV + kCvLanes };
    enum LightId { LIGHTS_LEN };

    static constexpr int kTolerance = 4;
    enum class Order { ByVoice, Interleaved };

    bool trackPitchCv = true;
    bool timingTolerance = true;
    Order order = Order::ByVoice;
    bool cut = false;

    Polytail()
    {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        auto* tails = configParam(PARAM_TAILS, 1.0F, 16.0F, 4.0F, "Tails per voice");
        tails->snapEnabled = true;
        tails->randomizeEnabled = false;
        configInput(INPUT_VOCT, "V/Oct");
        configInput(INPUT_GATE, "Gate");
        configOutput(OUTPUT_VOCT, "Polyphonic V/Oct");
        configOutput(OUTPUT_GATE, "Polyphonic gate");
        configBypass(INPUT_VOCT, OUTPUT_VOCT);
        configBypass(INPUT_GATE, OUTPUT_GATE);
        for (int lane = 0; lane < kCvLanes; ++lane) {
            const std::string number = std::to_string(lane + 1);
            configInput(INPUT_CV + lane, "CV " + number);
            configOutput(OUTPUT_CV + lane, "Polyphonic CV " + number);
            configBypass(INPUT_CV + lane, OUTPUT_CV + lane);
        }
    }

    json_t* dataToJson() override;
    void dataFromJson(json_t* rootJ) override;
    void onReset(const ResetEvent& e) override;
    void onPortChange(const PortChangeEvent& e) override;
    void onUnBypass(const UnBypassEvent& e) override;
    void process(const ProcessArgs& args) override;

   private:
    static_assert(+INPUT_VOCT == +OUTPUT_VOCT && +INPUT_CV == +OUTPUT_CV);

    static constexpr int kPitchCvPorts = 1 + kCvLanes;
    static constexpr int kHistory = kTolerance + 1;

    struct PatchedPorts {
        std::array<int, kPitchCvPorts> ports{};
        int count = 0;
    };

    struct Voice {
        rack::dsp::SchmittTrigger gate;
        int tail = 0;
        int followLeft = 0;
        std::array<std::array<float, kHistory>, kPitchCvPorts> history{};
    };

    PatchedPorts pitchCv_;
    int width_ = 0;

    std::array<Voice, PORT_MAX_CHANNELS> voices_{};
    int historyIndex_ = 0;
};
