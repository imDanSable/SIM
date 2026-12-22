#pragma once

#include "SpikeOutput.hpp"

#include <algorithm>
#include <cmath>

inline void Spike::measurePeriods(helper::VoiceMask edges) noexcept
{
    for (const int voice : edges) {
        const auto index = static_cast<std::size_t>(voice);
        if (lastEdgeTimes_[index] >= 0.0) {
            periods_[index] = static_cast<float>(clockTime_ - lastEdgeTimes_[index]);
        }
        lastEdgeTimes_[index] = clockTime_;
    }
}

inline void Spike::settleDelays(int voices, helper::VoiceMask held, float sampleTime) noexcept
{
    const auto pending = (delayMask_ & helper::VoiceMask::first(voices)).without(held);
    helper::VoiceMask due;
    for (const int voice : pending) {
        const auto index = static_cast<std::size_t>(voice);
        delays_[index] -= sampleTime;
        if (delays_[index] < 0.5F * sampleTime) { due |= helper::VoiceMask::of(voice); }
    }
    if (due.any()) { startDue(due); }
}

inline helper::VoiceMask Spike::progressPulses(int voices, float sampleTime) noexcept
{
    helper::VoiceMask high;
    for (int voice = 0; voice < voices; ++voice) {
        auto& pulse = pulses_[static_cast<std::size_t>(voice)];
        if (pulse.isHigh()) {
            if (pulse.process(sampleTime)) { high |= helper::VoiceMask::of(voice); }
        }
    }
    return high;
}

inline void Spike::progressPhase(std::uint8_t demand, int voices) noexcept
{
    if (!wantsGait(demand, GaitX::OUTPUT_PHI)) { return; }
    for (int voice = 0; voice < voices; ++voice) {
        const auto index = static_cast<std::size_t>(voice);
        const auto elapsed = static_cast<float>(clockTime_ - gaitOrigins_[index]);
        observation_.publishGait(GaitX::OUTPUT_PHI, voice,
                                 GaitX::stepPhaseVoltage(elapsed, periods_[index]));
    }
}

inline Spike::ClockStep Spike::orderClockEvents(
    const SpikeObservation::ClockSample& sample) noexcept
{
    const bool instant = resetMode_ == ResetMode::Instant;
    if (sample.resetEdge) {
        forgetEdgeTimes();
        if (instant) { clearPulses(helper::VoiceMask::first(kMaxVoices)); }
    }
    const auto order =
        helper::orderReset(sample.resetEdge, instant, helper::VoiceMask::first(sample.voices),
                           sample.driverEdges, pendingResets_);
    if (order.accepted.any()) { clearPulses(order.accepted); }
    ClockStep step;
    step.reverse = sample.reverseEdges.without(order.queued);
    step.restarts = order.restarts;
    step.steps = sample.forwardEdges.without(order.queued) | step.reverse | order.restarts;
    return step;
}

inline void Spike::measureClock(const SpikeObservation::ClockSample& sample,
                                float sampleTime) noexcept
{
    if (!measuring_) { return; }
    clockTime_ += static_cast<double>(sampleTime);
    measurePeriods(sample.driverEdges);
}

inline void Spike::publishGait(std::uint8_t gaitDemand,
                               int voices,
                               int gateCount,
                               float sampleTime,
                               const ClockStep& step) noexcept
{
    if (gaitDemand == 0) { return; }
    if (step.steps.any()) { enterGaitSteps(gaitDemand, step.steps, step.wraps, voices, gateCount); }
    progressPhase(gaitDemand, voices);
    progressEoc(sampleTime);
}
