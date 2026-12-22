#pragma once

#include "../../plugin.hpp"

#include <array>
#include <cstdint>

struct Gmod : Module {
    enum ParamId {
        PARAM_LENGTH_DIV,
        PARAM_LENGTH_MUL,
        PARAM_DLY_DIV,
        PARAM_DLY_MUL,
        PARAM_MODE,
        PARAM_SNAP,
        PARAM_RESET_BUTTON,
        PARAM_STRENGTH,
        PARAMS_LEN
    };
    enum InputId {
        INPUT_DRIVER,
        INPUT_TRIGGER,
        INPUT_LENGTH_DIV_CV,
        INPUT_LENGTH_MUL_CV,
        INPUT_DLY_DIV_CV,
        INPUT_DLY_MUL_CV,
        INPUTS_RESET,
        INPUT_STRENGTH_CV,
        INPUTS_LEN
    };
    enum OutputId { OUTPUT_GATEOUT, OUTPUTS_LEN };
    enum LightId { LIGHT_RESET, LIGHTS_LEN };
    enum class Snap : std::uint8_t { Off, Length, Delay };

    static constexpr int kMaxGates = 32;
    static constexpr std::array kRatioParams{PARAM_LENGTH_DIV, PARAM_LENGTH_MUL, PARAM_DLY_DIV,
                                             PARAM_DLY_MUL};
    static constexpr std::array kRatioRanges{8, 16, 32, 64};
    static constexpr int kDefaultRatioRange = 16;

    bool clearOnTrigger = false;
    bool rememberSpeed = true;

    Gmod();
    void process(const ProcessArgs& args) override;
    void onUnBypass(const UnBypassEvent& event) override;
    void onSampleRateChange(const SampleRateChangeEvent& event) override;
    void fromJson(json_t* rootJ) override;
    json_t* dataToJson() override;
    void dataFromJson(json_t* rootJ) override;

   private:
    struct Gate {
        double start = 0.0;
        double end = 0.0;
        bool reverse = false;
        bool active = false;
    };

    struct Channel {
        rack::dsp::SchmittTrigger driver;
        rack::dsp::SchmittTrigger trigger;
        double position = 0.0;
        double boundary = 1.0;
        double rate = 0.0;
        std::int64_t lastEdgeFrame = -1;
        double phase = 0.0;
        bool reverse = false;
        int gates = 0;
        std::array<Gate, kMaxGates> spans{};
    };

    template <bool Phasor>
    void processChannels(int channels, const ProcessArgs& args, bool guarded) noexcept;
    static bool advanceGates(Channel& channel) noexcept;
    static void startCycle(Channel& channel, const ProcessArgs& args) noexcept;
    void request(int c) noexcept;
    void restart(int c) noexcept;
    void reset(float sampleTime) noexcept;
    void changeMode(bool phasor) noexcept;
    void adoptChannels(int channels) noexcept;
    void forgetEdges() noexcept;
    void restoreRatioRanges(json_t* rootJ);

    std::array<Channel, PORT_MAX_CHANNELS> channels_{};
    rack::dsp::SchmittTrigger resetInput_;
    rack::dsp::BooleanTrigger resetButton_;
    bool phasor_ = false;
    int activeChannels_ = 0;
    int guard_ = 0;
};

extern rack::Model* modelGmod;
