#pragma once

#include "../../chain/EndpointObservation.hpp"
#include "../../chain/OutXGates.hpp"
#include "../../expanders/gaitx/GaitX.hpp"
#include "../../expanders/outx/OutX.hpp"
#include "../../helpers/ResetDetector.hpp"
#include "../../helpers/SchmittLevels.hpp"
#include "../../topology/OutXRoute.hpp"
#include "../../topology/StepCountWidget.hpp"

#include <algorithm>
#include <type_traits>
#include <utility>

class PhiObservation final {
   public:
    static constexpr int kMaxVoices = 16;

    struct Sample {
        bool demanded = false;
        int voices = 0;
        bool resetEdge = false;
        bool widthsMoved = false;
        bool nextConnected = false;
        std::uint16_t clockEdges = 0;
        std::uint16_t nextEdges = 0;
    };

    struct RightConsumers {
        GaitX* gait = nullptr;
        chain::OutXGates::Members outx{};
    };

    PhiObservation(Module& main,
                   int sourceInput,
                   int clockInput,
                   int nextInput,
                   int resetInput,
                   int mainOutput,
                   int gateOutput) noexcept;

    [[nodiscard]] std::uint16_t reverseNextEdges() const noexcept
    { return reverseNextEdges_; }
    [[nodiscard]] bool gateDemanded() const noexcept
    { return gateOutputConnected_; }
    [[nodiscard]] bool driverConnected() const noexcept
    { return clockConnected_; }
    [[nodiscard]] bool trackMode(int paramId) noexcept
    { return main_.params[paramId].getValue() >= 0.5F; }
    [[nodiscard]] bool phasorMode(int paramId) noexcept
    { return main_.params[paramId].getValue() >= 0.5F; }
    [[nodiscard]] bool bareChain() const noexcept
    {
        const auto* members = binding_.members();
        return members != nullptr && members->operationCount == 0;
    }
    [[nodiscard]] bool tickReXKnobs() noexcept;
    [[nodiscard]] bool panelTrackChain() const noexcept
    {
        const auto* members = binding_.members();
        return members != nullptr &&
               (members->operationCount == 0 || (members->inx == nullptr && !reXCvPatched_));
    }
    void adoptReXInputs() noexcept
    {
        const auto* members = binding_.members();
        reXCvPatched_ = members != nullptr && EndpointObservation::reXCvConnected(*members);
        reXTriggerPatched_ = members != nullptr && EndpointObservation::reXTriggerPatched(*members);
    }
    [[nodiscard]] bool readReXTriggers() noexcept
    { return reXTriggerPatched_ && EndpointObservation::readReXTriggers(*binding_.members()); }
    [[nodiscard]] std::uint64_t modxIdentity() const noexcept
    {
        const auto* members = binding_.members();
        return members != nullptr && members->modx != nullptr ? members->modx->bindingIdentity : 0;
    }
    [[nodiscard]] ModX::Step acquireModxStep(int step,
                                             bool mainDue,
                                             bool gateDue,
                                             bool firstStepRead) noexcept;
    const RightConsumers& bindChain() noexcept;
    [[nodiscard]] const RightConsumers& rightConsumers() const noexcept
    { return rightConsumers_; }
    void adoptStepCount(int stepCount) noexcept
    {
        if (stepCount == stepCount_) { return; }
        stepCount_ = stepCount;
        cachedLayoutValid_ = false;
        cachedRecipeMask_ = 0;
    }
    [[nodiscard]] int stepCount() const noexcept
    { return stepCount_; }
    [[nodiscard]] float baseValue(int position) noexcept
    {
        if (!sourceConnected_) { return 0.0F; }
        return main_.inputs[sourceInput_].getVoltage(position);
    }

    template <int SourceInput,
              int ClockInput,
              int NextInput,
              int ResetInput,
              typename AcceptNegativeNext>
    [[nodiscard]] Sample observeSample(float sampleTime,
                                       AcceptNegativeNext&& acceptNegativeNext) noexcept
    {
        Sample sample;
        sample.demanded = outputConnected_;
        sample.nextConnected = nextConnected_;

        sample.resetEdge = observeReset<ResetInput>();
        const bool clockInhibited = resetDetector_.inhibited(sampleTime);

        auto& clock = main_.inputs[ClockInput];
        auto& next = main_.inputs[NextInput];
        int clockWidth = 0;
        if (clockConnected_) { clockWidth = std::clamp(clock.getChannels(), 0, kMaxVoices); }
        int nextWidth = 0;
        if (nextConnected_) {
            reverseNextEdges_ = 0;
            nextWidth = std::clamp(next.getChannels(), 0, kMaxVoices);
        }
        sample.voices = clockWidth > 0 ? std::max(clockWidth, nextWidth) : 0;
        for (int voice = 0; voice < clockWidth; ++voice) {
            if (clockTriggers_[static_cast<std::size_t>(voice)].process(
                    clock.getVoltage(voice), helper::kSchmittLow, helper::kSchmittHigh)) {
                sample.clockEdges |= static_cast<std::uint16_t>(
                    clockWidth == 1 ? (1U << sample.voices) - 1U : 1U << voice);
            }
        }
        if (nextConnected_) {
            for (int voice = 0; voice < nextWidth; ++voice) {
                const float voltage = next.getVoltage(voice);
                const bool rising = nextTriggers_[static_cast<std::size_t>(voice)].process(
                    voltage, helper::kSchmittLow, helper::kSchmittHigh);
                const bool negativeRising =
                    negativeNextTriggers_[static_cast<std::size_t>(voice)].process(
                        -voltage, helper::kSchmittLow, helper::kSchmittHigh);
                if ((rising || negativeRising) && sample.voices > 0) {
                    const auto edge = static_cast<std::uint16_t>(
                        nextWidth == 1 ? (1U << sample.voices) - 1U : 1U << voice);
                    if (rising) { sample.nextEdges |= edge; }
                    if (negativeRising) { reverseNextEdges_ |= edge; }
                }
            }
            if (reverseNextEdges_ != 0) {
                if (acceptNegativeNext()) { sample.nextEdges |= reverseNextEdges_; }
                else {
                    reverseNextEdges_ = 0;
                }
            }
        }
        if (clockInhibited) {
            sample.clockEdges = 0;
            sample.nextEdges = 0;
            reverseNextEdges_ = 0;
        }
        sample.widthsMoved = widthsMoved<SourceInput>(sample.voices);
        return sample;
    }

    template <int SourceInput, int ClockInput, int NextInput, int ResetInput>
    [[nodiscard]] Sample observePhasor(float sampleTime) noexcept
    {
        Sample sample;
        sample.demanded = outputConnected_;
        sample.nextConnected = nextConnected_;
        sample.resetEdge = observeReset<ResetInput>();
        const bool nextInhibited = resetDetector_.inhibited(sampleTime);

        int clockWidth = 0;
        if (clockConnected_) {
            clockWidth = std::clamp(main_.inputs[ClockInput].getChannels(), 0, kMaxVoices);
        }
        int nextWidth = 0;
        if (nextConnected_) {
            nextWidth = std::clamp(main_.inputs[NextInput].getChannels(), 0, kMaxVoices);
        }
        sample.voices = clockWidth > 0 ? std::max(clockWidth, nextWidth) : 0;
        for (int voice = 0; voice < nextWidth; ++voice) {
            if (nextTriggers_[static_cast<std::size_t>(voice)].process(
                    main_.inputs[NextInput].getVoltage(voice), helper::kSchmittLow,
                    helper::kSchmittHigh)) {
                sample.nextEdges |= static_cast<std::uint16_t>(
                    nextWidth == 1 ? (1U << sample.voices) - 1U : 1U << voice);
            }
        }
        if (nextInhibited) { sample.nextEdges = 0; }
        sample.widthsMoved = widthsMoved<SourceInput>(sample.voices);
        return sample;
    }

    template <int SourceInput>
    [[nodiscard]] bool widthsMoved(int voices) noexcept
    {
        bool moved = voices != voices_;
        voices_ = voices;
        const int base = main_.inputs[SourceInput].getChannels();
        if (base != baseWidth_) {
            baseWidth_ = base;
            moved = true;
        }
        return moved;
    }

    template <int ClockInput>
    [[nodiscard]] float driverVoltage(int voice) noexcept
    { return main_.inputs[ClockInput].getPolyVoltage(voice); }

    template <int NextInput>
    [[nodiscard]] float nextVoltage(int voice) noexcept
    { return main_.inputs[NextInput].getPolyVoltage(voice); }

    template <typename Selector, typename Receiver>
    void acquire(std::uint16_t dueVoices,
                 bool readValue,
                 bool panelDue,
                 bool readKnobs,
                 bool widthsDue,
                 Selector&& selector,
                 Receiver&& receiver) noexcept
    {
        using SelectorType = std::remove_reference_t<Selector>;
        using ReceiverType = std::remove_reference_t<Receiver>;
        static_assert(std::is_nothrow_invocable_r_v<int, SelectorType&, int, int>);
        static_assert(std::is_nothrow_invocable_r_v<void, ReceiverType&, int,
                                                    const topology::ResolvedValue&>);
        struct Context {
            SelectorType& selector;
            ReceiverType& receiver;
        } context{selector, receiver};
        auto select = [](void* context, int voice, int length) noexcept {
            return static_cast<Context*>(context)->selector(voice, length);
        };
        auto receive = [](void* context, int voice, const topology::ResolvedValue& value) noexcept {
            static_cast<Context*>(context)->receiver(voice, value);
        };
        acquireImpl(dueVoices, readValue, panelDue, readKnobs, widthsDue, &context, select,
                    receive);
    }

    void publish(int voices,
                 std::uint16_t dueVoices,
                 std::span<const topology::ResolvedValue> held,
                 bool checkWidth) noexcept;
    [[nodiscard]] float gateDuration(int paramId) noexcept;
    void publishGateChannels(int voices) noexcept;
    void publishGateVoltages(int voices, std::uint16_t high) noexcept;
    [[nodiscard]] bool outxNormalledMode(OutX& outx) noexcept;
    [[nodiscard]] bool outxCutMode(OutX& outx) noexcept;
    void onPortChange(const Module::PortChangeEvent& event) noexcept;
    void initializeForAdd() noexcept;

   private:
    using SelectPosition = int (*)(void*, int, int) noexcept;
    using ReceiveValue = void (*)(void*, int, const topology::ResolvedValue&) noexcept;

    void acquireImpl(std::uint16_t dueVoices,
                     bool readValue,
                     bool panelDue,
                     bool readKnobs,
                     bool widthsDue,
                     void* context,
                     SelectPosition select,
                     ReceiveValue receive) noexcept;

    template <int ResetInput>
    [[nodiscard]] bool observeReset() noexcept
    {
        if (!resetConnected_ || !resetDetector_.edge(main_.inputs[ResetInput])) { return false; }
        resetEdgeDetectors();
        return true;
    }

    void resetClockDetectors() noexcept
    {
        for (auto& trigger : clockTriggers_) {
            trigger.reset();
        }
    }

    void resetNextDetectors() noexcept
    {
        for (auto& trigger : nextTriggers_) {
            trigger.reset();
        }
        for (auto& trigger : negativeNextTriggers_) {
            trigger.reset();
        }
    }

    void resetEdgeDetectors() noexcept
    {
        resetClockDetectors();
        resetNextDetectors();
    }

    Module& main_;
    int sourceInput_;
    int clockInput_;
    int nextInput_;
    int resetInput_;
    int mainOutput_;
    int gateOutput_;
    LeftBinding binding_;
    RightConsumers rightConsumers_{};
    std::array<rack::dsp::SchmittTrigger, kMaxVoices> clockTriggers_{};
    std::array<rack::dsp::SchmittTrigger, kMaxVoices> nextTriggers_{};
    std::array<rack::dsp::SchmittTrigger, kMaxVoices> negativeNextTriggers_{};
    std::uint16_t reverseNextEdges_ = 0;
    int voices_ = 0;
    bool sourceConnected_ = false;
    bool clockConnected_ = false;
    bool nextConnected_ = false;
    bool resetConnected_ = false;
    bool outputConnected_ = false;
    bool gateOutputConnected_ = false;
    int baseWidth_ = 0;
    helper::ResetDetector resetDetector_;
    topology::LayoutFacts cachedLayoutFacts_{};
    std::array<int, topology::kMaxInXPorts> inXPortChannels_{};
    bool inXWidthsValid_ = false;
    topology::StepChain cachedLayout_{};
    bool cachedLayoutValid_ = false;
    bool reXCvPatched_ = false;
    bool reXTriggerPatched_ = false;
    std::array<topology::ValueRecipe, chain_ui::kMaxStepCount> cachedRecipes_{};
    std::uint64_t cachedRecipeMask_ = 0;
    int stepCount_ = kPolyDomain;
};
