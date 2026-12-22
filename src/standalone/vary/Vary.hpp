#pragma once

#include "../../helpers/ResetDetector.hpp"
#include "../../helpers/SchmittLevels.hpp"
#include "../../plugin.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <string>

struct Vary : Module {
    enum ParamId {
        PARAM_TEMPO,
        PARAM_MIN,
        PARAM_MAX,
        PARAM_CHANGES,
        PARAM_JUMP,
        PARAM_INERTIA,
        PARAM_GLIDE,
        PARAM_STEPS,
        PARAM_CHANNELS,
        PARAMS_LEN
    };
    enum InputId {
        INPUT_TRIGGER,
        INPUT_RESET,
        INPUT_CHANGES_CV,
        INPUT_JUMP_CV,
        INPUT_INERTIA_CV,
        INPUT_GLIDE_CV,
        INPUT_STEPS_CV,
        INPUT_CHANNELS_CV,
        INPUTS_LEN
    };
    enum OutputId { OUTPUT_TRIG, OUTPUT_MAIN, OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    Vary()
    {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configParam(PARAM_TEMPO, 0.0F, 1.0F, 0.3877619F, "Tempo", " BPM", 17.0F, 60.0F, -60.0F);
        configParam<ChangesQuantity>(PARAM_CHANGES, 0.0F, 1.0F, 0.25F, "Changes", "%", 0.0F,
                                     100.0F);
        configParam(PARAM_MIN, -10.0F, 10.0F, 0.0F, "Minimum", " V");
        configParam(PARAM_MAX, -10.0F, 10.0F, 10.0F, "Maximum", " V");
        configParam(PARAM_JUMP, 0.0F, 1.0F, 0.5F, "Jump size per randomized step", "%", 0.0F,
                    100.0F);
        configParam(PARAM_INERTIA, 0.0F, 1.0F, 0.0F, "Inertia", "%", 0.0F, 100.0F);
        configParam(PARAM_GLIDE, 0.0F, 1.0F, 0.0F, "Glide", "%", 0.0F, 100.0F);
        configParam(PARAM_STEPS, 1.0F, 16.0F, 8.0F, "Steps")->snapEnabled = true;
        configParam(PARAM_CHANNELS, 1.0F, 16.0F, 1.0F, "Output channels")->snapEnabled = true;
        configInput(INPUT_TRIGGER, "Trigger");
        configInput(INPUT_CHANGES_CV, "Changes CV");
        configInput(INPUT_JUMP_CV, "Jump CV");
        configInput(INPUT_INERTIA_CV, "Inertia CV");
        configInput(INPUT_GLIDE_CV, "Glide CV");
        configInput(INPUT_STEPS_CV, "Steps CV");
        configInput(INPUT_RESET, "Reset");
        configInput(INPUT_CHANNELS_CV, "Channels CV");
        configOutput(OUTPUT_MAIN, "Modulation");
        configOutput(OUTPUT_TRIG, "Trigger");
        resetLoops();
    }

    void process(const ProcessArgs& args) override;
    void onSampleRateChange(const SampleRateChangeEvent& event) override;
    void onReset(const ResetEvent& event) override;
    json_t* dataToJson() override;
    void dataFromJson(json_t* rootJ) override;

    [[nodiscard]] std::optional<float> shownCount(int input, float value) const noexcept
    {
        const auto& cv = inputs[input];
        if (cv.channels == 0) { return std::nullopt; }
        return countWithCv(value, cv.voltages[0]);
    }
    [[nodiscard]] static float wheelBpm(float before, float after, float scrollY) noexcept
    {
        const float from = std::round(before);
        const float to = std::round(after);
        return to != from ? to : from + (scrollY > 0.0F ? 1.0F : -1.0F);
    }

   private:
    struct ChangesQuantity : rack::engine::ParamQuantity {
        std::string getString() override;
    };

    static constexpr int kChannels = PORT_MAX_CHANNELS;
    static constexpr int kSteps = 16;
    static constexpr float kPerVolt = 0.1F;
    static constexpr int kGlides = 4;
    static constexpr std::int32_t kPhase = 1 << 30;
    static constexpr std::int64_t kNever = std::numeric_limits<std::int64_t>::max();
    template <class T>
    using PerChannel = std::array<T, kChannels>;
    static_assert(kSteps == kChannels, "countWithCv() bounds both counts");

    struct Cv {
        const float* volts;
        int width;

        [[nodiscard]] float at(int channel) const noexcept
        { return width == 1 ? volts[0] : volts[channel]; }
    };
    [[nodiscard]] Cv jack(int input) const noexcept
    { return {inputs[input].voltages, inputs[input].channels}; }

    [[nodiscard]] static float countWithCv(float knob, float cv) noexcept
    {
        return std::min(std::max(1.0F, knob + (kSteps - 1) * kPerVolt * cv),
                        static_cast<float>(kSteps));
    }

    [[nodiscard]] static int count(float knob, float cv) noexcept
    { return static_cast<int>(countWithCv(knob, cv) + 0.5F); }
    [[nodiscard]] static float shareWithCv(float knob, float cv) noexcept
    { return std::min(std::max(0.0F, knob + kPerVolt * cv), 1.0F); }

    [[nodiscard]] int loopLengths(int channels, PerChannel<int>& lengths) const noexcept;
    [[nodiscard]] int changes(int total) const noexcept
    {
        const float share =
            shareWithCv(params[PARAM_CHANGES].value, inputs[INPUT_CHANGES_CV].voltages[0]);
        return static_cast<int>(share * static_cast<float>(total) + 0.5F);
    }
    struct Share {
        int rounds;
        std::uint32_t extra;
    };
    [[nodiscard]] Share share(const PerChannel<int>& lengths, int changes) const noexcept;
    void shuffle(rack::random::Xoroshiro128Plus& generator) noexcept;

    [[nodiscard]] static float unit(std::uint64_t draw) noexcept
    { return static_cast<float>(draw >> 40) * 0x1p-24F; }

    void control() noexcept;
    void sample() noexcept;
    [[nodiscard]] bool watch() noexcept;
    void fire(std::uint32_t due) noexcept;
    void resize() noexcept;
    void play(int first, int end) noexcept;
    void restart() noexcept;
    void resetLoops() noexcept;
    void tune() noexcept;

    [[nodiscard]] bool tickedByTrig(int lane, float volts) noexcept
    {
        return triggers_[static_cast<std::size_t>(lane)].process(volts, helper::kSchmittLow,
                                                                 helper::kSchmittHigh);
    }
    [[nodiscard]] bool tickedByTempo() noexcept
    {
        phase_ += increment_;
        return phase_ < increment_;
    }
    void step(std::uint32_t due) noexcept;
    static constexpr std::uint32_t kEvery = ~0U;
    template <class Serve>
    static void forEach(std::uint32_t due, Serve serve) noexcept
    {
        for (; due != 0; due &= due - 1U) {
            serve(std::countr_zero(due));
        }
    }
    [[nodiscard]] static float pace(float amount, float interval) noexcept
    { return static_cast<float>(kPhase) / std::max(std::min(amount, 1.0F) * interval, 1.0F); }
    void retarget(std::size_t lane, float delta, float amount, float interval) noexcept;
    void clearGlides(std::size_t lane) noexcept;
    void retime(Cv amountCv, int channels) noexcept;
    void glide() noexcept;

    std::uint32_t controlCounter_ = ~0U;
    int depth_ = 0;
    bool watching_ = false;
    int channels_ = 0;
    float channelsCv_ = 0.0F;
    helper::ResetDetector reset_;
    float sampleTime_ = 0.0F;

    PerChannel<rack::dsp::SchmittTrigger> triggers_{};
    std::uint32_t increment_ = 0;
    std::uint32_t phase_ = 0;
    float tunedTempo_ = 0.0F;

    PerChannel<std::array<float, kSteps>> loops_;
    PerChannel<std::uint32_t> falling_{};
    PerChannel<int> playhead_{};
    PerChannel<int> pick_{};
    PerChannel<int> extra_{};
    PerChannel<int> order_ = [] {
        PerChannel<int> order{};
        std::iota(order.begin(), order.end(), 0);
        return order;
    }();

    struct Glides {
        PerChannel<std::int32_t> remaining{};
        PerChannel<float> delta{};
    };
    std::array<Glides, kGlides> glides_{};
    PerChannel<float> target_{};
    PerChannel<std::int64_t> ticked_;
    PerChannel<std::uint32_t> low_{};
    PerChannel<float> speed_{};
    PerChannel<float> pace_{};
    PerChannel<float> interval_{};
    PerChannel<float> amount_{};
    float amountKnob_ = 0.0F;
    rack::random::Xoroshiro128Plus random_{rack::random::u64(), rack::random::u64()};
};
