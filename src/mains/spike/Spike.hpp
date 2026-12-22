#pragma once

#include "../../helpers/DurationQuantity.hpp"
#include "../../helpers/Phasor.hpp"
#include "../../helpers/ResetOrder.hpp"
#include "../../helpers/SegmentGeometry.hpp"
#include "../../topology/Connectable.hpp"
#include "../../topology/StepCountWidget.hpp"
#include "SpikeObservation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

struct Spike;

struct SpikeDurationQuantity : DurationQuantity {
    Spike* spike = nullptr;

    [[nodiscard]] bool usesMilliseconds() const noexcept override;
};

struct Spike : Main<Spike> {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::Spike;
    enum class ResetMode { NextClock = 0, Instant = 1 };
    enum class ClockDurationMode { Milliseconds = 0, Fraction = 1 };
    enum class ModxChanceMode { PerRatchet = 0, WholeStep = 1 };
    enum class Mode { ClockSample = 0, PhasorSample = 1, ClockTrack = 2, PhasorTrack = 3 };
    static constexpr int kMaxVoices = SpikeObservation::kMaxVoices;
    static constexpr int kPageGates = SpikeObservation::kPageGates;
    static constexpr int kMaxPages = SpikeObservation::kMaxPages;
    static constexpr int kMaxGates = kPageGates * kMaxPages;

    enum ParamId {
        ENUMS(PARAM_GATE, 16),
        PARAM_DURATION,
        PARAM_MODE,
        ENUMS(PARAM_GATE_EXTENSION, 48),
        PARAMS_LEN
    };
    enum InputId {
        INPUT_DRIVER,
        INPUT_NEXT,
        INPUT_RST,
        INPUT_DURATION_CV,
        INPUT_DELAY,
        INPUT_DURATION_CV_2,
        INPUT_DELAY_2,
        INPUT_DURATION_CV_3,
        INPUT_DELAY_3,
        INPUT_DURATION_CV_4,
        INPUT_DELAY_4,
        INPUTS_LEN
    };
    enum OutputId { OUTPUT_GATE, OUTPUTS_LEN };
    enum LightId { ENUMS(LIGHTS_GATE, kMaxGates), LIGHTS_LEN };

    static constexpr SpikeObservation::PageInputs kDurationCvInputs{
        INPUT_DURATION_CV, INPUT_DURATION_CV_2, INPUT_DURATION_CV_3, INPUT_DURATION_CV_4};
    static constexpr SpikeObservation::PageInputs kDelayCvInputs{INPUT_DELAY, INPUT_DELAY_2,
                                                                 INPUT_DELAY_3, INPUT_DELAY_4};

    [[nodiscard]] static constexpr int gateParamId(int gate) noexcept
    { return spikeAppendedId(PARAM_GATE, PARAM_GATE_EXTENSION, gate); }

    [[nodiscard]] static constexpr int gateLightId(int gate) noexcept
    { return LIGHTS_GATE + gate; }

    Spike();

    void onPortChange(const PortChangeEvent& event) override;

    void onMembersChange() override;

    void onReset(const ResetEvent& event) override;

    void onUnBypass(const UnBypassEvent& event) override;

    void onRandomize(const RandomizeEvent& event) override;

    [[nodiscard]] ResetMode resetMode() const noexcept
    { return resetMode_; }

    void setResetMode(ResetMode mode) noexcept
    { resetMode_ = mode; }

    [[nodiscard]] bool allowReverse() const noexcept
    { return allowReverse_; }

    void setAllowReverse(bool enabled) noexcept
    { allowReverse_ = enabled; }

    [[nodiscard]] ClockDurationMode clockDurationMode() const noexcept
    { return durationMode_; }

    void setClockDurationMode(ClockDurationMode mode) noexcept
    { durationMode_ = mode; }

    [[nodiscard]] ModxChanceMode modxChanceMode() const noexcept
    { return modxChanceMode_; }

    void setModxChanceMode(ModxChanceMode mode) noexcept
    { modxChanceMode_ = mode; }

    [[nodiscard]] int gateCount() const noexcept
    { return gateCount_; }

    [[nodiscard]] bool connectEnds() const noexcept
    { return connectEnds_; }

    void setConnectEnds(bool enabled) noexcept
    { connectEnds_ = enabled; }

    [[nodiscard]] bool rebaseOnReset() const noexcept
    { return rebaseOnReset_; }

    void setRebaseOnReset(bool enabled) noexcept
    { rebaseOnReset_ = enabled; }

    [[nodiscard]] bool phasorSelected() noexcept
    {
        const auto mode = static_cast<Mode>(params[PARAM_MODE].getValue());
        return mode == Mode::PhasorSample || mode == Mode::PhasorTrack;
    }

    [[nodiscard]] std::uint64_t displayGates() const noexcept
    { return displayGates_; }
    [[nodiscard]] int displayActive() const noexcept
    { return displayActive_; }

    [[nodiscard]] static constexpr float gateBrightness(bool enabled,
                                                        std::uint64_t played,
                                                        int gate) noexcept
    {
        if (!enabled) { return 0.0F; }
        return ((played >> gate) & 1U) != 0 ? 1.0F : 0.2F;
    }

    [[nodiscard]] float gateLight(int gate, std::uint64_t played) const
    { return gateBrightness(params[gateParamId(gate)].value >= 0.5F, played, gate); }

    [[nodiscard]] static std::vector<int> hiddenCvInputs(int firstHiddenPage)
    {
        std::vector<int> inputs;
        for (int page = firstHiddenPage; page < kMaxPages; ++page) {
            const auto index = static_cast<std::size_t>(page);
            inputs.push_back(kDurationCvInputs[index]);
            inputs.push_back(kDelayCvInputs[index]);
        }
        return inputs;
    }

    void setGateCount(int gateCount) noexcept
    {
        gateCount_ = chain_ui::validStepCount(gateCount);
        noteControlChange();
    }

    json_t* dataToJson() override;

    void dataFromJson(json_t* root) override;

   private:
    struct ClockStep {
        helper::VoiceMask steps;
        helper::VoiceMask restarts;
        helper::VoiceMask reverse;
        helper::VoiceMask wraps;
    };

    struct PhasorStep {
        helper::VoiceMask steps;
        helper::VoiceMask stepped;
        helper::VoiceMask wraps;
        helper::VoiceMask high;
    };

    enum class PhasorWindow : std::uint8_t { Off, Live, Whole };

    struct PhasorGate {
        float delay = 0.0F;
        float end = 0.0F;
        float carry = 0.0F;
        ModX::Step ratchets;
        float chance = 0.0F;
        std::uint16_t drawn = 0;
        std::uint16_t skipped = 0;
        PhasorWindow window = PhasorWindow::Off;
        int carryFrom = -1;
        int left = -1;
    };

    struct ModxGate {
        ModX::Step controls;
        float chance = 0.0F;
        bool skip = false;
        bool sustain = false;
        bool train = false;
    };

    void publishGates(helper::VoiceMask high,
                      int voices,
                      bool gateConnected,
                      bool outDemand) noexcept;
    void progressEoc(float sampleTime) noexcept;

    [[nodiscard]] ClockStep orderClockEvents(const SpikeObservation::ClockSample& sample) noexcept;
    void measureClock(const SpikeObservation::ClockSample& sample, float sampleTime) noexcept;
    void publishGait(std::uint8_t gaitDemand,
                     int voices,
                     int gateCount,
                     float sampleTime,
                     const ClockStep& step) noexcept;
    void publishSampleGate(const SpikeObservation::ClockSample& sample,
                           bool outDemand,
                           float sampleTime,
                           const ClockStep& step) noexcept;
    void publishTrackGate(const SpikeObservation::ClockSample& sample,
                          bool outDemand,
                          float sampleTime,
                          const ClockStep& step) noexcept;
    [[nodiscard]] bool trackGateOn(topology::StepRoute route, int voice) noexcept;
    [[nodiscard]] bool routeGateOn(topology::StepRoute route, bool level) const noexcept
    {
        if (route.port >= 0 && (!route.combine || !level)) { return level; }
        return ((gatePattern_ >> route.step) & 1U) != 0;
    }
    [[nodiscard]] helper::VoiceMask soundingGates(helper::VoiceMask high,
                                                  int voices,
                                                  float sampleTime) noexcept;

    [[nodiscard]] bool stepPlayhead(int voice, bool restart, bool backward) noexcept;
    void adoptClockDemand(helper::VoiceMask steps, bool gateConnected) noexcept;

    friend class Main<Spike>;
    void route(const ProcessArgs& args, Notices notices);
    [[nodiscard]] bool tickTrack() noexcept;
    void clockSample(const ProcessArgs& args, Notices notices);
    void clockTrack(const ProcessArgs& args, Notices notices, bool nudged);
    void phasorSample(const ProcessArgs& args, Notices notices);
    void phasorTrack(const ProcessArgs& args, Notices notices, bool nudged);

    [[nodiscard]] PhasorStep advancePhasor(const SpikeObservation::PhasorSample& sample,
                                           std::uint8_t gaitDemand,
                                           Notices notices,
                                           bool wrapEnters) noexcept;
    void publishPhasor(const SpikeObservation::PhasorSample& sample,
                       SpikeObservation::RightDemand demand,
                       const PhasorStep& step,
                       float sampleTime) noexcept;
    [[nodiscard]] phasor::Position phasorPosition(int voice, int length, bool connectEnds) noexcept
    {
        return phasorVoices_[static_cast<std::size_t>(voice)].locate(
            observation_.driverVoltage(voice), length, connectEnds);
    }
    [[nodiscard]] bool ratchetOpen(PhasorGate& gate, float progress) noexcept;
    [[nodiscard]] bool trackPhasorGateHigh(int voice, float progress) noexcept;
    [[nodiscard]] static float windowEnd(float delay, float duration) noexcept
    { return delay + std::clamp(duration, 0.0F, 1.0F); }
    void restartPhasor(int voices, bool connectEnds) noexcept;
    [[nodiscard]] helper::VoiceMask offsetPhasor(helper::VoiceMask edges,
                                                 bool connectEnds) noexcept;
    [[nodiscard]] helper::VoiceMask enterPhasorSteps(helper::VoiceMask steps,
                                                     int voices,
                                                     bool gateConnected) noexcept;
    void reselectPhasor(helper::VoiceMask due,
                        int voices,
                        bool gateConnected,
                        int gateCount,
                        bool structural) noexcept;
    void placePhasor(int voice, bool stepped, bool connectEnds) noexcept;
    void placeGait(std::uint8_t demand,
                   helper::VoiceMask voices,
                   int count,
                   int gateCount) noexcept;
    void armPhasorGates(helper::VoiceMask entered, helper::VoiceMask stepped) noexcept;
    void armTrackPhasorGates(helper::VoiceMask entered, helper::VoiceMask stepped) noexcept;
    void armPhasorWindow(ModX* modx, int voice, int gate, float& knob) noexcept;
    void drawRatchet(PhasorGate& gate, std::uint16_t ratchet) noexcept;

    void adoptSelectors() noexcept;
    void acquireChains(helper::VoiceMask voices, int gateCount) noexcept
    {
        observation_.acquireChains(voices, gateCount, chains_,
                                   mode_ == Mode::ClockSample || mode_ == Mode::PhasorSample);
    }
    [[nodiscard]] ClockStep enterClockStep(bool gateConnected, ClockStep step) noexcept;
    [[nodiscard]] ClockStep enterClockTrackStep(bool gateConnected, ClockStep step) noexcept;
    void followTrackDisplay(bool active) noexcept;
    void followTrackChains(int gateCount, int voices, helper::VoiceMask entered) noexcept;
    void adoptWidths(int gateCount, bool gateConnected, int voices) noexcept;
    SpikeObservation::RightDemand adoptStepDemand(helper::VoiceMask steps,
                                                  bool gateConnected) noexcept;

    [[nodiscard]] static constexpr bool wantsGait(std::uint8_t demand,
                                                  GaitX::OutputId output) noexcept
    { return ((demand >> output) & 1U) != 0; }

    void measurePeriods(helper::VoiceMask edges) noexcept;

    void progressPhase(std::uint8_t demand, int voices) noexcept;

    void settleDelays(int voices, helper::VoiceMask held, float sampleTime) noexcept;

    [[nodiscard]] helper::VoiceMask progressPulses(int voices, float sampleTime) noexcept;

    enum ReinitPart : unsigned {
        REINIT_POSITIONS = 1U << 0U,
        REINIT_TIMING = 1U << 1U,
        REINIT_GATES = 1U << 2U,
        REINIT_DISPLAY = 1U << 3U,
        REINIT_OUTPUTS = 1U << 4U,
    };
    void reinit(unsigned parts) noexcept;
    [[nodiscard]] Notices adoptNotices(Notices notices) noexcept;
    void forgetEdgeTimes() noexcept;
    void clearPulses(helper::VoiceMask mask) noexcept;

    void startDue(helper::VoiceMask due) noexcept;
    void startRatchet(std::size_t index) noexcept;
    [[nodiscard]] ModX* beginArming(helper::VoiceMask steps) noexcept;
    void armGate(ModX* modx, int voice, int gate, float& knob, float sampleTime) noexcept;
    void armSteps(helper::VoiceMask steps, float sampleTime) noexcept;
    [[nodiscard]] bool sampleGateOn(const topology::StepRoute& route, int voice) noexcept;
    void armTrackSteps(helper::VoiceMask steps, float sampleTime) noexcept;
    [[nodiscard]] ModxGate decideModx(ModX& modx, int playhead, bool trains) noexcept;
    [[nodiscard]] bool armModulated(ModX& modx, int voice, int playhead, float period) noexcept;
    [[nodiscard]] static bool skips(float chance) noexcept;
    void enterGaitSteps(std::uint8_t demand,
                        helper::VoiceMask steps,
                        helper::VoiceMask wraps,
                        int voices,
                        int gateCount) noexcept;
    void armEoc(helper::VoiceMask wraps) noexcept;
    void publishGaitSteps(std::uint8_t demand, helper::VoiceMask voices, int gateCount) noexcept;
    void routeOutSteps(helper::VoiceMask steps) noexcept;

    SpikeObservation observation_;
    std::uint64_t gatePattern_ = 0;
    int gateCount_ = kPageGates;
    int observedGateCount_ = kPageGates;
    Mode mode_ = Mode::ClockSample;
    std::uint64_t displayGates_ = helper::segmentMask(0, kPageGates, kPageGates);
    std::uint8_t displayActive_ = 0;
    std::array<int, kMaxVoices> playheads_{};
    helper::VoiceMask pendingResets_;
    std::array<topology::StepChain, kMaxVoices> chains_{};
    ResetMode resetMode_ = ResetMode::Instant;
    bool allowReverse_ = false;
    std::array<dsp::PulseGenerator, kMaxVoices> pulses_{};
    std::array<float, kMaxVoices> delays_{};
    std::array<float, kMaxVoices> pendingDurations_{};
    helper::VoiceMask delayMask_;
    bool gatePath_ = false;
    helper::VoiceMask trainMask_;
    std::array<float, kMaxVoices> intervals_{};
    std::array<float, kMaxVoices> chances_{};
    std::array<std::uint8_t, kMaxVoices> ratchetsLeft_{};
    helper::VoiceMask sustainMask_;
    std::array<double, kMaxVoices> lastEdgeTimes_{};
    std::array<float, kMaxVoices> periods_{};
    double clockTime_ = 0.0;
    bool measuring_ = false;
    bool fractional_ = true;
    std::array<double, kMaxVoices> gaitOrigins_{};
    std::array<dsp::PulseGenerator, kMaxVoices> gaitPulses_{};
    helper::VoiceMask eocHigh_;
    chain::OutXGates outx_{observation_.outMembers()};
    helper::VoiceMask outCut_;
    ClockDurationMode durationMode_ = ClockDurationMode::Fraction;
    ModxChanceMode modxChanceMode_ = ModxChanceMode::PerRatchet;
    bool connectEnds_ = false;
    bool rebaseOnReset_ = false;
    float trackKnob_ = 1.0F;
    std::array<phasor::Voice, kMaxVoices> phasorVoices_{};
    std::array<PhasorGate, kMaxVoices> phasorGates_{};
    std::array<std::array<dsp::PulseGenerator, kMaxGates>, kMaxVoices> carries_{};
    std::array<std::uint64_t, kMaxVoices> carryPositions_{};
    helper::VoiceMask carryVoices_;
    std::array<std::array<float, kMaxGates>, kMaxVoices> carryDelays_{};
    std::array<std::array<float, kMaxGates>, kMaxVoices> carryDurations_{};
    std::array<std::uint64_t, kMaxVoices> carryPending_{};
};

inline bool SpikeDurationQuantity::usesMilliseconds() const noexcept
{
    return spike != nullptr && !spike->phasorSelected() &&
           spike->clockDurationMode() == Spike::ClockDurationMode::Milliseconds;
}

extern template class Main<Spike>;
