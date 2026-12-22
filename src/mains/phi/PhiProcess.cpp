#include "PhiShared.hpp"  // IWYU pragma: keep

#include <algorithm>
#include <bit>

bool Phi::updateGatePeriods(const PhiObservation::Sample& sample,
                            float sampleTime,
                            bool phaseDemand) noexcept
{
    bool fractional = false;
    if (!phaseDemand) {
        fractional =
            clockDurationMode_.load(std::memory_order_relaxed) == ClockDurationMode::Fraction;
    }
    const bool fractionTiming = phaseDemand || fractional;
    if (!fractionTiming) {
        fractionTimingActive_ = false;
        return fractional;
    }
    if (!fractionTimingActive_) {
        resetGatePeriods();
        fractionTimingActive_ = true;
    }

    if (sample.resetEdge) {
        lastClockTimes_ = {};
        clockPeriodKnown_ = {};
        phaseElapsed_ = {};
    }

    gateClockTime_ += static_cast<double>(sampleTime);
    if (sample.clockEdges == 0) { return fractional; }
    for (int voice = 0; voice < sample.voices; ++voice) {
        const auto bit = static_cast<std::uint16_t>(1U << voice);
        if ((sample.clockEdges & bit) == 0) { continue; }
        const auto index = static_cast<std::size_t>(voice);
        if (clockPeriodKnown_[index]) {
            clockPeriods_[index] = static_cast<float>(gateClockTime_ - lastClockTimes_[index]);
        }
        lastClockTimes_[index] = gateClockTime_;
        clockPeriodKnown_[index] = true;
    }
    return fractional;
}

void Phi::updateModxTiming(const PhiObservation::Sample& sample,
                           const ProcessArgs& args,
                           const Step& step) noexcept
{
    if (sample.clockEdges != 0 || sample.resetEdge) { measureModxPeriods(sample, args); }
    const auto timingVoices = static_cast<std::uint16_t>(
        ((sample.demanded ? modxGlideVoices_ : 0) | (step.gateDemanded ? modxRepeatVoices_ : 0)) &
        ((1U << sample.voices) - 1U));
    if (timingVoices == 0) { return; }
    for (int voice = 0; voice < sample.voices; ++voice) {
        const auto bit = static_cast<std::uint16_t>(1U << voice);
        if ((timingVoices & bit) == 0) { continue; }
        auto& state = modVoices_[static_cast<std::size_t>(voice)];
        if ((step.modxEnteredVoices & bit) != 0) { state.elapsed = 0.0F; }
        else {
            state.elapsed += args.sampleTime;
        }
    }
}

float Phi::modxProgress(int voice) const noexcept
{
    const auto& state = modVoices_[static_cast<std::size_t>(voice)];
    return state.period > 0.0F ? std::clamp(state.elapsed / state.period, 0.0F, 1.0F) : 1.0F;
}

[[gnu::always_inline]] inline Phi::FinalGate Phi::computeFinalGate(
    const PhiObservation::Sample& sample,
    float sampleTime,
    std::uint16_t gateVoices,
    bool fractional,
    bool phaseDemand) noexcept
{
    if (!gatePlayable_) {
        if (activeGateVoices_ != 0) { clearGatePulses(); }
        return {sample.voices, 0};
    }

    const std::uint16_t ordinaryGates = static_cast<std::uint16_t>(
        gateVoices & (modxIdentity_ != 0 ? ~modxRepeatVoices_ : 0xffffU));
    if (ordinaryGates != 0) {
        const float duration = observation_.gateDuration(PARAM_GATE_DURATION);
        if (phaseDemand) {
            fractional =
                clockDurationMode_.load(std::memory_order_relaxed) == ClockDurationMode::Fraction;
        }
        for (int voice = 0; voice < sample.voices; ++voice) {
            const auto bit = static_cast<std::uint16_t>(1U << voice);
            if ((ordinaryGates & bit) == 0) { continue; }
            const auto index = static_cast<std::size_t>(voice);
            const float period = clockPeriods_[index];
            gatePulses_[index].trigger(fractional && period > 0.0F ? duration * period
                                       : fractional                ? sampleTime
                                                                   : duration);
            activeGateVoices_ |= bit;
        }
    }

    std::uint16_t high = 0;
    std::uint16_t stillActive = 0;
    for (int voice = 0; voice < sample.voices; ++voice) {
        const auto bit = static_cast<std::uint16_t>(1U << voice);
        if ((activeGateVoices_ & bit) == 0) { continue; }
        auto& pulse = gatePulses_[static_cast<std::size_t>(voice)];
        if (pulse.process(sampleTime)) { high |= bit; }
        if (pulse.isHigh()) { stillActive |= bit; }
    }
    activeGateVoices_ = stillActive;

    if (modxIdentity_ != 0) {
        for (int voice = 0; voice < sample.voices; ++voice) {
            const auto bit = static_cast<std::uint16_t>(1U << voice);
            const auto& state = modVoices_[static_cast<std::size_t>(voice)];
            const int repetitions = state.controls.repetitions;
            if (repetitions <= 1) { continue; }
            if (state.period <= 0.0F) {
                if ((gateVoices & bit) != 0) { high |= bit; }
                continue;
            }
            const float progress = modxProgress(voice);
            if (progress < 1.0F && ModX::repetitionOpen(state.controls, progress)) { high |= bit; }
        }
    }

    return {sample.voices, high};
}

void Phi::publishGait(GaitX& gait,
                      const PhiObservation::Sample& sample,
                      float sampleTime,
                      const Step& step) noexcept
{
    const auto gaitMask = gaitMask_;
    const auto activeVoices = static_cast<std::uint16_t>((1U << sample.voices) - 1U);
    const bool gaitEoc = (gaitMask & (1U << GaitX::OUTPUT_EOC)) != 0;
    const bool gaitStep = (gaitMask & (1U << GaitX::OUTPUT_STEP)) != 0;
    const bool widthChanged = sample.voices != publishedGaitVoices_;
    if (widthChanged) {
        for (int output = 0; output < GaitX::OUTPUTS_LEN; ++output) {
            if ((gaitMask & (1U << output)) == 0) { continue; }
            const auto id = static_cast<GaitX::OutputId>(output);
            if (gait.outputChannels(id) != sample.voices) {
                gait.publishChannels(id, sample.voices);
            }
        }
        publishedGaitVoices_ = sample.voices;
    }
    if (gaitEoc) {
        if (sample.resetEdge) {
            gaitPulses_ = {};
            activeGaitVoices_ = 0;
        }
        const auto wraps = static_cast<std::uint16_t>(step.wrapVoices & activeVoices);
        for (auto bits = wraps; bits != 0; bits &= static_cast<std::uint16_t>(bits - 1U)) {
            gaitPulses_[static_cast<std::size_t>(std::countr_zero(bits))].trigger(0.001F);
        }
        std::uint16_t high = 0;
        std::uint16_t stillActive = 0;
        for (auto bits = static_cast<std::uint16_t>((activeGaitVoices_ | wraps) & activeVoices);
             bits != 0; bits &= static_cast<std::uint16_t>(bits - 1U)) {
            const int voice = std::countr_zero(bits);
            const auto bit = static_cast<std::uint16_t>(1U << voice);
            auto& pulse = gaitPulses_[static_cast<std::size_t>(voice)];
            if (pulse.process(sampleTime)) { high |= bit; }
            if (pulse.isHigh()) { stillActive |= bit; }
        }
        activeGaitVoices_ = stillActive;
        const auto changed =
            widthChanged ? activeVoices
                         : static_cast<std::uint16_t>((high ^ publishedGaitHigh_) & activeVoices);
        for (auto bits = changed; bits != 0; bits &= static_cast<std::uint16_t>(bits - 1U)) {
            const int voice = std::countr_zero(bits);
            gait.publishVoltage(GaitX::OUTPUT_EOC, voice,
                                (high & (1U << voice)) != 0 ? 10.0F : 0.0F);
        }
        publishedGaitHigh_ = high;
    }
    if (gaitStep) {
        auto stepDue = step.gaitStepVoices;
        if (widthChanged) { stepDue |= activeVoices; }
        if (stepDue != 0) {
            const auto mapping = gait.currentStepMapping();
            for (int voice = 0; voice < sample.voices; ++voice) {
                if ((stepDue & (1U << voice)) == 0) { continue; }
                const auto index = static_cast<std::size_t>(voice);
                gait.publishVoltage(
                    GaitX::OUTPUT_STEP, voice,
                    GaitX::currentStepVoltage(mapping, playheads_[index], lengths_[index],
                                              observation_.stepCount()));
            }
        }
    }
}

inline void Phi::publishClockPhase(GaitX& gait,
                                   const PhiObservation::Sample& sample,
                                   float sampleTime,
                                   const Step& step) noexcept
{
    for (int voice = 0; voice < sample.voices; ++voice) {
        const auto bit = static_cast<std::uint16_t>(1U << voice);
        auto& elapsed = phaseElapsed_[static_cast<std::size_t>(voice)];
        if ((step.stepEdges & bit) != 0 || (step.restartVoices & bit) != 0) { elapsed = 0.0F; }
        else {
            elapsed += sampleTime;
        }
        gait.publishVoltage(
            GaitX::OUTPUT_PHI, voice,
            GaitX::stepPhaseVoltage(elapsed, clockPeriods_[static_cast<std::size_t>(voice)]));
    }
}

inline void Phi::orderEvents(const PhiObservation::Sample& sample, Step& step) noexcept
{
    readGateDemand(step);
    const bool mainUnpublished = sample.demanded && publishedMainVoices_ <= 0 && sample.voices > 0;
    step.initialize = step.initialize || mainUnpublished;

    step.stepEdges = sample.nextConnected ? sample.nextEdges : sample.clockEdges;
    const auto activeVoices = static_cast<std::uint16_t>((1U << sample.voices) - 1U);
    if (sample.resetEdge) {
        if (resetMode_ == ResetMode::Instant) {
            pendingResetVoices_ = 0;
            step.restartVoices = activeVoices;
        }
        else {
            pendingResetVoices_ = activeVoices;
        }
    }
    if (pendingResetVoices_ != 0) {
        pendingResetVoices_ &= activeVoices;
        const auto acceptedPendingResets =
            static_cast<std::uint16_t>(sample.clockEdges & pendingResetVoices_);
        pendingResetVoices_ &= static_cast<std::uint16_t>(~acceptedPendingResets);
        step.restartVoices |= acceptedPendingResets;
    }
    step.stepEdges &= static_cast<std::uint16_t>(~pendingResetVoices_);
    const auto steppedVoices = static_cast<std::uint16_t>(step.stepEdges | step.restartVoices);
    step.selectionDueVoices = steppedVoices;
    if (step.initialize) { step.selectionDueVoices |= activeVoices; }
    step.modxLatchVoices =
        static_cast<std::uint16_t>(steppedVoices | (mainUnpublished ? activeVoices : 0));
    if (steppedVoices != 0) {
        adoptSelectors();
        if (outxPatched_) { latchOutxModes(step); }
    }
    if (step.restartVoices != 0) { restartModx(sample.voices, step.restartVoices); }
}

inline void Phi::publishClockGate(const PhiObservation::Sample& sample,
                                  float sampleTime,
                                  const Step& step) noexcept
{
    const bool phaseDemand = (gaitMask_ & (1U << GaitX::OUTPUT_PHI)) != 0;
    bool fractional = false;
    if (step.gateDemanded || phaseDemand) {
        fractional = updateGatePeriods(sample, sampleTime, phaseDemand);
    }
    else {
        fractionTimingActive_ = false;
    }
    if (!step.gateDemanded) { return; }
    const auto gateVoices = static_cast<std::uint16_t>(step.stepEdges | step.restartVoices);
    if (gateVoices != 0) {
        gatePlayable_ = false;
        for (int voice = 0; voice < sample.voices; ++voice) {
            gatePlayable_ |= lengths_[static_cast<std::size_t>(voice)] > 0;
        }
    }
    if (sample.resetEdge) { clearGatePulses(); }
    publishGate(computeFinalGate(sample, sampleTime, gateVoices, fractional, phaseDemand), step);
}

[[gnu::always_inline]] inline void Phi::route(const ProcessArgs& args, Notices notices)
{
    Step step;
    if (notices.structural()) { adoptStructure(step); }
    step.nudged = observation_.readReXTriggers();
    const auto& consumers = observation_.rightConsumers();

    if (phasorDriver_) {
        const bool tick = controlsDue();
        if (tick) { adoptSelectors(); }
        if (trackHold_) { phasorTrack(args.sampleTime, tick, step); }
        else {
            phasorSample(args.sampleTime, step);
        }
    }
    else {
        const auto sample =
            observation_.observeSample<INPUT_CV, INPUT_CLOCK, INPUT_NEXT, INPUT_RST>(
                args.sampleTime, [this]() noexcept { return allowReverse_; });
        if (sample.widthsMoved) { noteStructureChange(); }
        if ((sample.widthsMoved || step.structural) && outxPatched_) { outx_.widen(sample.voices); }
        orderEvents(sample, step);

        if (trackHold_) { clockTrack(sample, step); }
        else {
            clockSample(sample, step);
        }

        if (modxIdentity_ != 0) { updateModxTiming(sample, args, step); }
        publishMain(sample, step);
        publishClockGate(sample, args.sampleTime, step);
        if (gaitMask_ != 0) {
            publishGait(*consumers.gait, sample, args.sampleTime, step);
            if ((gaitMask_ & (1U << GaitX::OUTPUT_PHI)) != 0) {
                publishClockPhase(*consumers.gait, sample, args.sampleTime, step);
            }
        }
    }

    if ((step.selectionDueVoices & 1U) != 0) { showStep(); }
}

template class Main<Phi>;
