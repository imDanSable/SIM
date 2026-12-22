#pragma once

#include "../../chain/EndpointObservation.hpp"
#include "../../chain/OutXGates.hpp"
#include "../../expanders/gaitx/GaitX.hpp"
#include "../../expanders/modx/ModX.hpp"
#include "../../expanders/outx/OutX.hpp"
#include "../../helpers/ResetDetector.hpp"
#include "../../helpers/SchmittLevels.hpp"
#include "../../helpers/VoiceMask.hpp"
#include "../../plugin.hpp"
#include "../../topology/OutXRoute.hpp"
#include "../../topology/ReXWindow.hpp"
#include "../../topology/StepChain.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

[[nodiscard]] constexpr int spikeAppendedId(int first, int extension, int index) noexcept
{ return index < 16 ? first + index : extension + index - 16; }

class SpikeObservation final {
   public:
    static constexpr int kMaxVoices = 16;
    static constexpr int kPageGates = 16;
    static constexpr int kMaxPages = 4;
    using PageInputs = std::array<int, kMaxPages>;

    struct ClockSample {
        int voices = 0;
        helper::VoiceMask driverEdges;
        helper::VoiceMask forwardEdges;
        helper::VoiceMask reverseEdges;
        bool gateConnected = false;
        bool resetEdge = false;
        bool widthsMoved = false;
        std::uint64_t layoutPadding = 0;
    };

    struct PhasorSample {
        int voices = 0;
        helper::VoiceMask nextEdges;
        bool gateConnected = false;
        bool resetEdge = false;
        bool widthsMoved = false;
    };

    struct RightDemand {
        std::uint8_t gait = 0;
        bool out = false;
    };

    struct OutRoute {
        int output = -1;
        bool cut = false;
    };

    SpikeObservation(Module& main,
                     int driverInput,
                     int nextInput,
                     int resetInput,
                     int gateOutput,
                     int gateParam,
                     int extensionGateParam,
                     int durationParam,
                     const PageInputs& durationCvInputs,
                     const PageInputs& delayCvInputs) noexcept
        : main_(main),
          driverInput_(driverInput),
          nextInput_(nextInput),
          resetInput_(resetInput),
          gateOutput_(gateOutput),
          gateParam_(gateParam),
          extensionGateParam_(extensionGateParam),
          durationParam_(durationParam),
          durationCv_{durationCvInputs},
          delayCv_{delayCvInputs}
    {
    }

    [[nodiscard]] int selectedMode(int modeParam) const noexcept
    { return static_cast<int>(main_.params[modeParam].getValue()); }

    [[nodiscard]] [[gnu::always_inline]] ClockSample observeClockSample(float sampleTime,
                                                                        bool allowReverse) noexcept
    {
        ClockSample sample;
        bool clockInhibited = false;
        const bool ready = observeStart(sampleTime, sample.resetEdge, clockInhibited);
        sample.gateConnected = gateConnected_;
        if (!ready) { return sample; }

        auto& driver = main_.inputs[driverInput_];
        const int lanes = std::clamp(driver.getChannels(), 1, kMaxVoices);
        int voices = lanes;
        if (nextConnected_) {
            voices = std::clamp(main_.inputs[nextInput_].getChannels(), 1, kMaxVoices);
        }
        sample.widthsMoved = moveWidths(lanes, voices);
        sample.voices = voices;
        helper::VoiceMask edges;
        for (int lane = 0; lane < driverLanes_; ++lane) {
            const float voltage = driver.getVoltage(lane);
            if (driverTriggers_[static_cast<std::size_t>(lane)].process(
                    voltage, helper::kSchmittLow, helper::kSchmittHigh)) {
                edges |= helper::VoiceMask::of(lane);
            }
        }
        const auto live = helper::VoiceMask::first(voices);
        if (driverLanes_ == 1 && edges.any()) { edges = live; }
        edges &= live;
        helper::VoiceMask forward = edges;
        helper::VoiceMask reverse;
        if (nextConnected_) {
            forward = {};
            observeNext(voices, allowReverse, forward, reverse);
        }
        sample.driverEdges = clockInhibited ? helper::VoiceMask{} : edges;
        if (!clockInhibited) {
            sample.forwardEdges = forward;
            sample.reverseEdges = reverse;
        }
        return sample;
    }

    [[nodiscard]] [[gnu::always_inline]] PhasorSample observePhasor(float sampleTime) noexcept
    {
        PhasorSample sample;
        bool nextInhibited = false;
        const bool ready = observeStart(sampleTime, sample.resetEdge, nextInhibited);
        sample.gateConnected = gateConnected_;
        if (!ready) { return sample; }
        const int lanes = std::clamp(main_.inputs[driverInput_].getChannels(), 1, kMaxVoices);
        int voices = lanes;
        if (nextConnected_) {
            voices =
                std::max(voices, std::clamp(main_.inputs[nextInput_].getChannels(), 1, kMaxVoices));
        }
        sample.widthsMoved = moveWidths(lanes, voices);
        sample.voices = voices;
        if (nextConnected_) {
            observeNextRises(voices, sample.nextEdges, [](int, float) noexcept {});
            if (nextInhibited) { sample.nextEdges = {}; }
        }
        return sample;
    }

    [[nodiscard]] float driverVoltage(int voice) noexcept
    { return main_.inputs[driverInput_].getPolyVoltage(static_cast<std::uint8_t>(voice)); }

    [[nodiscard]] float nextEdgeVoltage(int voice) const noexcept
    { return nextEdgeVoltages_[static_cast<std::size_t>(voice)]; }

    [[nodiscard]] bool acquireGate(int step) noexcept
    { return gateOn(step); }

    [[nodiscard]] std::uint64_t watchGatePattern(int gateCount) noexcept
    { return gatePattern(gateCount); }
    [[nodiscard]] float watchDuration() noexcept
    { return main_.params[durationParam_].getValue(); }
    [[nodiscard]] bool tickReXKnobs(int gateCount) noexcept;

    void acquireChains(helper::VoiceMask dueVoices,
                       int gateCount,
                       std::span<topology::StepChain> chains,
                       bool readKnobs) noexcept;

    [[nodiscard]] const topology::InXLanes& inXLanes() const noexcept
    { return inXLanes_; }

    void acquireReXChains(helper::VoiceMask dueVoices,
                          int gateCount,
                          std::span<topology::StepChain> chains) noexcept;

    [[nodiscard]] bool reXCvPatched() const noexcept
    { return reXCvPatched_; }
    [[nodiscard]] bool readReXTriggers() noexcept
    { return reXTriggerPatched_ && EndpointObservation::readReXTriggers(*binding_.members()); }

    [[nodiscard]] bool acquireInXGate(int port, int lane) noexcept
    {
        const auto* members = binding_.members();
        if (members == nullptr || members->inx == nullptr) { return false; }
        const auto index = static_cast<std::size_t>(port);
        const int channel = lane < inXLanes_.widths[index] ? lane : 0;
        auto& gate = inXGates_[index][static_cast<std::size_t>(lane)];
        gate.process(EndpointObservation::inXVoltage(*members, port, channel), helper::kSchmittLow,
                     helper::kSchmittHigh);
        return gate.isHigh();
    }

    [[nodiscard]] bool takeShownGatesStale() noexcept
    { return std::exchange(shownGatesStale_, false); }

    void staleShownGates() noexcept
    { shownGatesStale_ = true; }

    [[nodiscard]] std::uint64_t panelGates(int gateCount) noexcept;

    [[nodiscard]] bool driverConnected() const noexcept
    { return driverConnected_; }

    [[nodiscard]] int voices() const noexcept
    { return voices_; }

    [[nodiscard]] bool delayConnected() const noexcept
    { return delayCv_.anyConnected; }

    [[nodiscard]] bool delaySourced(int gate) const noexcept
    { return delayCv_.source(gate) >= 0; }

    [[nodiscard]] ModX* beginModxStep() noexcept
    {
        const auto* members = binding_.members();
        ModX* modx = members != nullptr ? members->modx : nullptr;
        repetitionsPatched_ = false;
        if (modx != nullptr) {
            modx->beginStep();
            repetitionsPatched_ = modx->connected_[ModX::INPUT_REPS];
        }
        return modx;
    }

    [[nodiscard]] ModX::Step acquireModxStep(ModX& modx, int step) noexcept
    { return modx.acquireGateStep(step); }

    [[nodiscard]] bool repetitionsPatched() const noexcept
    { return repetitionsPatched_; }

    [[nodiscard]] float gateDuration() noexcept
    { return main_.params[durationParam_].getValue(); }

    [[nodiscard]] float durationCv(int gate) noexcept
    {
        const int source = durationCv_.source(gate);
        if (source < 0) { return 0.0F; }
        return main_.inputs[source].getPolyVoltage(PageCv::lane(gate)) * 0.2F;
    }

    [[nodiscard]] float delayFraction(int gate) noexcept
    {
        const int source = delayCv_.source(gate);
        if (source < 0) { return 0.0F; }
        return std::clamp(main_.inputs[source].getPolyVoltage(PageCv::lane(gate)) * 0.1F, 0.0F,
                          1.0F);
    }

    void publishGate(helper::VoiceMask highVoices, int voices) noexcept
    {
        auto& output = main_.outputs[gateOutput_];
        const auto live = helper::VoiceMask::first(voices);
        highVoices &= live;
        helper::VoiceMask changed = highVoices ^ publishedHigh_;
        if (!publishedGateValid_ || voices != publishedVoices_) {
            output.setChannels(voices);
            publishedVoices_ = voices;
            publishedGateValid_ = true;
            changed = live;
        }
        for (const int voice : changed) {
            output.setVoltage(highVoices.has(voice) ? 10.0F : 0.0F, voice);
        }
        publishedHigh_ = highVoices;
    }

    void bindRight() noexcept;
    void bindLeft() noexcept;

    RightDemand acquireRightDemand() noexcept;

    [[nodiscard]] RightDemand rightDemand() const noexcept
    { return {.gait = gaitDemand_, .out = outDemand_}; }

    [[nodiscard]] OutRoute outRoute(int position) const noexcept
    {
        const int output = topology::outxOutput(outPages_, position);
        if (output < 0) { return {}; }
        return {.output = output,
                .cut = outPages_[static_cast<std::size_t>(output / OutX::OUTPUTS_LEN)].cut};
    }

    [[nodiscard]] const chain::OutXGates::Members& outMembers() const noexcept
    { return outMembers_; }

    [[nodiscard]] GaitX::CurrentStepMapping gaitStepMapping() const noexcept
    { return gait_->currentStepMapping(); }

    void publishGaitChannels(int channels) noexcept;

    void publishGait(GaitX::OutputId output, int voice, float voltage) noexcept
    { gait_->publishVoltage(output, voice, voltage); }

    void onPortChange(const Module::PortChangeEvent& event) noexcept
    {
        if (event.type == Port::INPUT && event.portId == driverInput_) {
            driverConnected_ = event.connecting;
            voices_ = 0;
            driverLanes_ = 0;
            if (!event.connecting) { publishedGateValid_ = false; }
        }
        else if (event.type == Port::OUTPUT && event.portId == gateOutput_) {
            gateConnected_ = event.connecting;
            publishedGateValid_ = false;
        }
        else if (event.type == Port::INPUT && event.portId == nextInput_) {
            nextConnected_ = event.connecting;
        }
        else if (event.type == Port::INPUT && event.portId == resetInput_) {
            resetConnected_ = event.connecting;
        }
        else if (event.type != Port::INPUT ||
                 !(durationCv_.onPortChange(event) || delayCv_.onPortChange(event))) {
            return;
        }
    }

    void reset() noexcept
    {
        invalidateDriverStates();
        publishedGateValid_ = false;
        resetDetector_.reset();
        resetNextDetectors();
        binding_.invalidate();
    }

   private:
    [[nodiscard]] bool gateOn(int step) const noexcept
    {
        return main_.params[spikeAppendedId(gateParam_, extensionGateParam_, step)].getValue() >=
               0.5F;
    }
    [[nodiscard]] std::uint64_t gatePattern(int gateCount) const noexcept
    {
        std::uint64_t pattern = 0;
        for (int step = 0; step < gateCount; ++step) {
            if (gateOn(step)) { pattern |= std::uint64_t{1} << step; }
        }
        return pattern;
    }

    struct PageCv {
        PageInputs inputs;
        std::array<bool, kMaxPages> connected{};
        PageInputs sources{-1, -1, -1, -1};
        bool anyConnected = false;

        [[nodiscard]] int source(int gate) const noexcept
        { return sources[static_cast<std::size_t>(gate / kPageGates)]; }

        [[nodiscard]] static std::uint8_t lane(int gate) noexcept
        { return static_cast<std::uint8_t>(gate % kPageGates); }

        [[nodiscard]] bool onPortChange(const Module::PortChangeEvent& event) noexcept
        {
            const auto input = std::find(inputs.begin(), inputs.end(), event.portId);
            if (input == inputs.end()) { return false; }
            connected[static_cast<std::size_t>(input - inputs.begin())] = event.connecting;
            refreshSources();
            return true;
        }

        void refreshSources() noexcept
        {
            const bool others = connected[1] || connected[2] || connected[3];
            anyConnected = connected[0] || others;
            for (std::size_t page = 0; page < inputs.size(); ++page) {
                const std::size_t jack = connected[0] && !others ? 0 : page;
                sources[page] = connected[jack] ? inputs[jack] : -1;
            }
        }
    };

    [[nodiscard]] [[gnu::always_inline]] bool observeStart(float sampleTime,
                                                           bool& resetEdge,
                                                           bool& inhibited) noexcept
    {
        resetEdge = resetConnected_ && resetDetector_.edge(main_.inputs[resetInput_]);
        if (resetEdge) { invalidateDriverStates(); }
        inhibited = resetDetector_.inhibited(sampleTime);
        return driverConnected_;
    }

    [[nodiscard]] [[gnu::always_inline]] bool moveWidths(int lanes, int voices) noexcept
    {
        if (lanes == driverLanes_ && voices == voices_) [[likely]] { return false; }
        driverLanes_ = lanes;
        voices_ = voices;
        return true;
    }

    void invalidateDriverStates() noexcept
    {
        for (auto& trigger : driverTriggers_) {
            trigger.reset();
        }
    }

    void buildChains(const LeftBinding::Chain* members,
                     helper::VoiceMask dueVoices,
                     int gateCount,
                     std::span<topology::StepChain> chains,
                     bool panelDue) noexcept;

    template <typename Negative>
    void observeNextRises(int voices, helper::VoiceMask& forward, Negative&& negative) noexcept
    {
        auto& next = main_.inputs[nextInput_];
        for (int voice = 0; voice < voices; ++voice) {
            const float voltage = next.getPolyVoltage(static_cast<std::uint8_t>(voice));
            const auto index = static_cast<std::size_t>(voice);
            if (nextForward_[index].process(voltage, helper::kSchmittLow, helper::kSchmittHigh)) {
                forward |= helper::VoiceMask::of(voice);
                nextEdgeVoltages_[index] = voltage;
            }
            negative(voice, voltage);
        }
    }

    void observeNext(int voices,
                     bool allowReverse,
                     helper::VoiceMask& forward,
                     helper::VoiceMask& reverse) noexcept
    {
        observeNextRises(voices, forward, [&](int voice, float voltage) noexcept {
            if (nextReverse_[static_cast<std::size_t>(voice)].process(-voltage, helper::kSchmittLow,
                                                                      helper::kSchmittHigh) &&
                allowReverse) {
                reverse |= helper::VoiceMask::of(voice);
            }
        });
    }

    void resetNextDetectors() noexcept
    {
        for (auto& trigger : nextForward_) {
            trigger.reset();
        }
        for (auto& trigger : nextReverse_) {
            trigger.reset();
        }
    }

    Module& main_;
    int driverInput_;
    int nextInput_;
    int resetInput_;
    int gateOutput_;
    int gateParam_;
    int extensionGateParam_;
    int durationParam_;
    PageCv durationCv_;
    PageCv delayCv_;
    bool driverConnected_ = false;
    bool resetConnected_ = false;
    bool nextConnected_ = false;
    bool gateConnected_ = false;
    int voices_ = 0;
    int driverLanes_ = 0;
    std::array<rack::dsp::SchmittTrigger, kMaxVoices> driverTriggers_{};
    std::array<rack::dsp::SchmittTrigger, kMaxVoices> nextForward_{};
    std::array<rack::dsp::SchmittTrigger, kMaxVoices> nextReverse_{};
    std::array<float, kMaxVoices> nextEdgeVoltages_{};
    helper::ResetDetector resetDetector_;
    bool publishedGateValid_ = false;
    int publishedVoices_ = 1;
    helper::VoiceMask publishedHigh_;
    LeftBinding binding_;
    std::array<topology::ReXWindow, topology::kMaxReX> shown_{};
    bool shownGatesStale_ = true;
    topology::InXLanes inXLanes_{};
    bool reXCvPatched_ = false;
    bool reXTriggerPatched_ = false;
    std::array<std::array<rack::dsp::SchmittTrigger, 16>, topology::kMaxInXPorts> inXGates_{};
    GaitX* gait_ = nullptr;
    std::uint8_t gaitDemand_ = 0;
    chain::OutXGates::Members outMembers_{};
    std::array<topology::OutXPage, topology::kMaxOutXPages> outPages_{};
    bool outDemand_ = false;
    bool repetitionsPatched_ = false;
};
