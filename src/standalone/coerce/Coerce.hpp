#pragma once

#include <array>
#include <cstddef>

#include "../../helpers/SelectionQuantize.hpp"
#include "../../plugin.hpp"

struct Coerce : Module {
    enum ParamId { PARAMS_LEN };
    enum InputId { SELECTIONS1_INPUT, IN1_INPUT, TRIGGER_INPUT, INPUTS_LEN };
    enum OutputId { OUT1_OUTPUT, OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    enum class RestrictMethod { RESTRICT = 0, OctaveFold = 1 };

    RestrictMethod restrictMethod = RestrictMethod::OctaveFold;
    helpers::quantize::Direction roundingMethod = helpers::quantize::Direction::Closest;

    json_t* dataToJson() override;
    void dataFromJson(json_t* rootJ) override;
    void onReset(const ResetEvent& e) override;
    void onPortChange(const PortChangeEvent& e) override;
    void onUnBypass(const UnBypassEvent& e) override;
    void process(const ProcessArgs& args) override;

   private:
    void sampleAndHold();
    void trackAndHold();

    bool triggerConnected_ = false;
    std::array<std::array<int, 2>, 6> rows_{};
    std::size_t rowCount_ = 0;
    dsp::SchmittTrigger trigger_;
};

struct Coerce6 : Coerce {
    enum ParamId { PARAMS_LEN };
    enum InputId {
        SELECTIONS1_INPUT,
        SELECTIONS2_INPUT,
        SELECTIONS3_INPUT,
        SELECTIONS4_INPUT,
        SELECTIONS5_INPUT,
        SELECTIONS6_INPUT,
        IN1_INPUT,
        IN2_INPUT,
        IN3_INPUT,
        IN4_INPUT,
        IN5_INPUT,
        IN6_INPUT,
        TRIGGER_INPUT,
        INPUTS_LEN
    };
    enum OutputId {
        OUT1_OUTPUT,
        OUT2_OUTPUT,
        OUT3_OUTPUT,
        OUT4_OUTPUT,
        OUT5_OUTPUT,
        OUT6_OUTPUT,
        OUTPUTS_LEN
    };
    enum LightId { LIGHTS_LEN };

    Coerce6();
};

struct Coerce1 : Coerce {
    Coerce1();
};
