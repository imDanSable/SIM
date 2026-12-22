#pragma once

#include "../../helpers/Phasor.hpp"
#include "../../plugin.hpp"
#include "../../topology/Composition.hpp"
#include "../../topology/Connectable.hpp"
#include "../../topology/StepCountWidget.hpp"
#include "PhiObservation.hpp"

#include <atomic>

struct Phi : Main<Phi> {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::Phi;
    enum ParamId { PARAM_DRIVER_MODE, PARAM_HOLD_MODE, PARAM_GATE_DURATION, PARAMS_LEN };
    enum InputId { INPUT_CV, INPUT_CLOCK, INPUT_NEXT, INPUT_RST, INPUTS_LEN };
    enum OutputId { OUTPUT_GATE, OUTPUT, OUTPUTS_LEN };
    static constexpr int kStepLightColours = 3;
    enum LightId { ENUMS(LIGHT_STEP, 16 * kStepLightColours), LIGHTS_LEN };
    enum class DriverMode { Clock = 0, Phasor = 1 };
    enum class HoldMode { Sample = 0, Track = 1 };
    enum class ResetMode { NextClock = 0, Instant = 1 };
    enum class ClockDurationMode { Milliseconds = 0, Fraction = 1 };

    Phi();
    void onPortChange(const PortChangeEvent& event) override;
    void onMembersChange() override;
    void onReset(const ResetEvent& event) override;
    void onUnBypass(const UnBypassEvent& event) override;
    void onSampleRateChange(const SampleRateChangeEvent& event) override;
    json_t* dataToJson() override;
    void dataFromJson(json_t* root) override;
    [[nodiscard]] DriverMode driverMode() const noexcept;
    [[nodiscard]] HoldMode holdMode() const noexcept;
    [[nodiscard]] bool allowReverse() const noexcept;
    void setAllowReverse(bool enabled) noexcept;
    [[nodiscard]] ResetMode resetMode() const noexcept;
    void setResetMode(ResetMode mode) noexcept;
    [[nodiscard]] ClockDurationMode clockDurationMode() const noexcept;
    void setClockDurationMode(ClockDurationMode mode) noexcept;
    [[nodiscard]] bool connectEnds() const noexcept;
    void setConnectEnds(bool enabled) noexcept;
    [[nodiscard]] bool rebaseOnReset() const noexcept;
    void setRebaseOnReset(bool enabled) noexcept;
    [[nodiscard]] int stepCount() const noexcept
    { return stepCount_; }
    void setStepCount(int stepCount) noexcept;
    void onAdd(const AddEvent& event) override
    {
        observation_.initializeForAdd();
        Connectable::onAdd(event);
    }

   private:
    enum ReinitPart : unsigned {
        REINIT_POSITIONS = 1U << 0U,
        REINIT_MAIN = 1U << 1U,
        REINIT_GATE = 1U << 2U,
        REINIT_MODX_STAMPS = 1U << 3U,
    };
    void reinit(unsigned parts) noexcept;
    void clearGatePulses() noexcept;
    void resetGatePeriods() noexcept;
    [[nodiscard]] bool updateGatePeriods(const PhiObservation::Sample& sample,
                                         float sampleTime,
                                         bool phaseDemand) noexcept;
    struct Step {
        bool physicalGateDemanded = false;
        bool gateDemanded = false;
        bool initialize = false;
        bool structural = false;
        bool nudged = false;
        std::uint16_t stepEdges = 0;
        std::uint16_t restartVoices = 0;
        std::uint16_t modxLatchVoices = 0;
        std::uint16_t selectionDueVoices = 0;
        std::uint16_t wrapVoices = 0;
        std::uint16_t modxEnteredVoices = 0;
        std::uint16_t mainPublishVoices = 0;
        bool checkMainWidth = false;
        std::uint16_t gaitStepVoices = 0;
    };
    friend class Main<Phi>;
    void route(const ProcessArgs& args, Notices notices);
    void adoptStructure(Step& step) noexcept;
    void adoptSelectors() noexcept;
    void showStep() noexcept;
    void moveStepLight(int& published, int step, int colour, float dim) noexcept;
    struct FinalGate {
        int voices = 0;
        std::uint16_t high = 0;
    };
    [[nodiscard]] FinalGate computeFinalGate(const PhiObservation::Sample& sample,
                                             float sampleTime,
                                             std::uint16_t gateVoices,
                                             bool fractional,
                                             bool phaseDemand) noexcept;
    void publishPhysicalGate(const FinalGate& gate) noexcept;
    void publishGate(const FinalGate& gate, const Step& step) noexcept;
    void latchOutxModes(const Step& step) noexcept;
    void readGateDemand(Step& step) noexcept;
    void updateModxTiming(const PhiObservation::Sample& sample,
                          const ProcessArgs& args,
                          const Step& step) noexcept;
    void measureModxPeriods(const PhiObservation::Sample& sample, const ProcessArgs& args) noexcept;
    [[nodiscard]] float modxProgress(int voice) const noexcept;
    void publishGait(GaitX& gait,
                     const PhiObservation::Sample& sample,
                     float sampleTime,
                     const Step& step) noexcept;
    void publishClockPhase(GaitX& gait,
                           const PhiObservation::Sample& sample,
                           float sampleTime,
                           const Step& step) noexcept;
    void restartModx(int voices, std::uint16_t restartVoices) noexcept;
    void orderEvents(const PhiObservation::Sample& sample, Step& step) noexcept;
    void publishClockGate(const PhiObservation::Sample& sample,
                          float sampleTime,
                          const Step& step) noexcept;
    [[nodiscard]] std::uint16_t acquireBaseTrack(int voices, std::uint16_t dueVoices) noexcept;

    void clockSample(const PhiObservation::Sample& sample, Step& step) noexcept;
    void clockTrack(const PhiObservation::Sample& sample, Step& step) noexcept;
    struct PhasorStart {
        PhiObservation::Sample sample;
        std::uint16_t gateHigh = 0;
    };
    [[nodiscard]] PhasorStart advancePhasor(float sampleTime, bool sampleHold, Step& step) noexcept;
    void phasorSample(float sampleTime, Step& step) noexcept;
    void phasorTrack(float sampleTime, bool tick, Step& step) noexcept;
    void publishPhasor(const PhiObservation::Sample& sample,
                       std::uint16_t gateHigh,
                       float sampleTime,
                       const Step& step) noexcept;
    [[nodiscard]] std::uint16_t enterPhasorSteps(const PhiObservation::Sample& sample,
                                                 std::uint16_t dueVoices,
                                                 bool readKnobs,
                                                 bool connectEnds,
                                                 Step& step) noexcept;
    void placePhasor(int voice, int freshLength, bool stepped, bool connectEnds) noexcept;
    [[nodiscard]] std::uint16_t reselectPhasorTrack(std::uint16_t liveVoices,
                                                    bool demanded,
                                                    bool rexMoved,
                                                    Step& step) noexcept;
    [[nodiscard]] phasor::Position phasorPosition(int voice, int length, bool connectEnds) noexcept;
    [[nodiscard]] bool phasorGateOpen(int voice, float progress, bool repeats) noexcept;
    void restartPhasor(int voices, bool connectEnds) noexcept;
    [[nodiscard]] std::uint16_t offsetPhasor(const PhiObservation::Sample& sample,
                                             bool connectEnds) noexcept;

    [[nodiscard]] int latchModxSelection(int voice,
                                         int freshLength,
                                         bool latchDue,
                                         bool mainDemanded,
                                         bool gateDemanded,
                                         bool& stepRead,
                                         std::uint16_t& enteredVoices) noexcept;
    [[nodiscard]] int selectPosition(int voice,
                                     int freshLength,
                                     bool mainDemanded,
                                     Step& step,
                                     bool& modxStepRead) noexcept;
    void hold(int voice, const topology::ResolvedValue& selected) noexcept;
    void markWrap(int voice, int freshLength, bool reverse, Step& step) noexcept;
    void publishMain(const PhiObservation::Sample& sample, const Step& step) noexcept;

    PhiObservation observation_;
    std::array<int, PhiObservation::kMaxVoices> playheads_{};
    std::array<int, PhiObservation::kMaxVoices> lengths_{};
    std::array<topology::ResolvedValue, PhiObservation::kMaxVoices> held_{};
    struct ModVoice {
        ModX::Step controls{};
        int selectedPosition = -1;
        float elapsed = 0.0F;
        float period = 0.0F;
        std::int64_t lastClockFrame = -1;
        float published = 0.0F;
        float glideFrom = 0.0F;
        float glideStart = 0.0F;
        bool publicationValid = false;
    };
    std::array<ModVoice, PhiObservation::kMaxVoices> modVoices_{};
    std::array<topology::ResolvedValue, PhiObservation::kMaxVoices> modulated_{};
    std::uint64_t modxIdentity_ = 0;
    std::uint16_t modxGlideVoices_ = 0;
    std::uint16_t modxGlidingVoices_ = 0;
    std::uint16_t modxRepeatVoices_ = 0;
    std::array<rack::dsp::PulseGenerator, PhiObservation::kMaxVoices> gatePulses_{};
    std::array<rack::dsp::PulseGenerator, PhiObservation::kMaxVoices> gaitPulses_{};
    std::array<float, PhiObservation::kMaxVoices> phaseElapsed_{};
    std::array<float, PhiObservation::kMaxVoices> clockPeriods_{};
    std::array<double, PhiObservation::kMaxVoices> lastClockTimes_{};
    std::array<bool, PhiObservation::kMaxVoices> clockPeriodKnown_{};
    std::uint16_t activeGateVoices_ = 0;
    chain::OutXGates outx_{observation_.rightConsumers().outx};
    std::array<topology::OutXPage, topology::kMaxOutXPages> outxPages_{};
    bool outxPatched_ = false;
    bool outxCut_ = false;
    std::uint16_t activeGaitVoices_ = 0;
    std::uint16_t publishedGaitHigh_ = 0;
    std::uint8_t gaitMask_ = 0;
    int publishedGaitVoices_ = -1;
    int publishedMainVoices_ = -1;
    int publishedGateVoices_ = -1;
    bool gatePlayable_ = false;
    bool trackHold_ = false;
    std::uint16_t pendingResetVoices_ = 0;
    bool allowReverse_ = false;
    ResetMode resetMode_ = ResetMode::Instant;
    std::atomic<ClockDurationMode> clockDurationMode_{ClockDurationMode::Milliseconds};
    double gateClockTime_ = 0.0;
    std::array<phasor::Voice, PhiObservation::kMaxVoices> phasorVoices_{};
    std::array<float, PhiObservation::kMaxVoices> phasorGateDurations_{};
    bool phasorDriver_ = false;
    bool connectEnds_ = false;
    bool rebaseOnReset_ = false;
    int stepCount_ = kPolyDomain;
    bool fractionTimingActive_ = false;
    int publishedStep_ = -1;
    int publishedJump_ = -1;
    int publishedRatchet_ = -1;
};

extern template class Main<Phi>;
