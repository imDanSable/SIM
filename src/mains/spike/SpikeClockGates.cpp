#include "Spike.hpp"

#include <bit>

ModX* Spike::beginArming(helper::VoiceMask steps) noexcept
{
    delayMask_ = delayMask_.without(steps);
    trainMask_ = trainMask_.without(steps);
    for (const int voice : steps& sustainMask_) {
        pulses_[static_cast<std::size_t>(voice)].reset();
    }
    sustainMask_ = sustainMask_.without(steps);
    return observation_.beginModxStep();
}

void Spike::armGate(ModX* modx, int voice, int gate, float& knob, float sampleTime) noexcept
{
    const auto index = static_cast<std::size_t>(voice);
    const float period = periods_[index];
    if (modx != nullptr && armModulated(*modx, voice, playheads_[index], period)) { return; }
    if (knob < 0.0F) { knob = observation_.gateDuration(); }
    const float delay = period > 0.0F ? observation_.delayFraction(gate) : 0.0F;
    const float fraction = std::clamp(knob + observation_.durationCv(gate), 0.0F, 1.0F);
    float seconds = fraction;
    if (fractional_) { seconds = period > 0.0F ? fraction * period : sampleTime; }
    if (delay > 0.0F) {
        delays_[index] = delay * period;
        pendingDurations_[index] = seconds;
        delayMask_ |= helper::VoiceMask::of(voice);
        return;
    }
    pulses_[index].trigger(seconds);
}

void Spike::armSteps(helper::VoiceMask steps, float sampleTime) noexcept
{
    ModX* const modx = beginArming(steps);
    float knob = -1.0F;
    for (const int voice : steps) {
        const auto index = static_cast<std::size_t>(voice);
        const auto route = chains_[index].route(playheads_[index], observation_.inXLanes());
        if (sampleGateOn(route, voice)) { armGate(modx, voice, route.step, knob, sampleTime); }
    }
}

void Spike::armTrackSteps(helper::VoiceMask steps, float sampleTime) noexcept
{
    ModX* const modx = beginArming(steps);
    float knob = -1.0F;
    for (const int voice : steps) {
        const auto index = static_cast<std::size_t>(voice);
        const int gate = chains_[index].route(playheads_[index], observation_.inXLanes()).step;
        armGate(modx, voice, gate, knob, sampleTime);
    }
}

bool Spike::armModulated(ModX& modx, int voice, int playhead, float period) noexcept
{
    const auto modulated = decideModx(modx, playhead, period > 0.0F);
    if (modulated.skip) { return true; }
    const auto& mod = modulated.controls;
    const auto index = static_cast<std::size_t>(voice);
    const auto bit = helper::VoiceMask::of(voice);
    if (modulated.sustain) {
        pulses_[index].trigger(std::numeric_limits<float>::max());
        sustainMask_ |= bit;
    }
    else if (modulated.train) {
        const float interval = period / static_cast<float>(mod.repetitions);
        intervals_[index] = interval;
        pendingDurations_[index] = interval * std::max(mod.repetitionDuration, 0.001F);
        chances_[index] = modulated.chance;
        ratchetsLeft_[index] = static_cast<std::uint8_t>(mod.repetitions - 1);
        delays_[index] = interval;
        delayMask_ |= bit;
        trainMask_ |= bit;
        startRatchet(index);
    }
    return modulated.sustain || modulated.train;
}

void Spike::startRatchet(std::size_t index) noexcept
{
    if (skips(chances_[index])) { return; }
    pulses_[index].trigger(pendingDurations_[index]);
}

void Spike::startDue(helper::VoiceMask due) noexcept
{
    for (const int voice : due) {
        const auto index = static_cast<std::size_t>(voice);
        if (!trainMask_.has(voice)) {
            delayMask_ = delayMask_.without(helper::VoiceMask::of(voice));
            pulses_[index].trigger(pendingDurations_[index]);
            continue;
        }
        if (--ratchetsLeft_[index] == 0) {
            delayMask_ = delayMask_.without(helper::VoiceMask::of(voice));
            trainMask_ = trainMask_.without(helper::VoiceMask::of(voice));
        }
        delays_[index] += intervals_[index];
        startRatchet(index);
    }
}

bool Spike::trackGateOn(topology::StepRoute route, int voice) noexcept
{
    return routeGateOn(
        route, route.port >= 0 &&
                   observation_.acquireInXGate(route.port, route.lane < 0 ? voice : route.lane));
}

helper::VoiceMask Spike::soundingGates(helper::VoiceMask high,
                                       int voices,
                                       float sampleTime) noexcept
{
    const auto& lanes = observation_.inXLanes();
    helper::VoiceMask sounding;
    for (const int voice : high) {
        const auto index = static_cast<std::size_t>(voice);
        if (trackGateOn(chains_[index].route(playheads_[index], lanes), voice)) {
            sounding |= helper::VoiceMask::of(voice);
        }
    }
    for (const int voice : carryVoices_& helper::VoiceMask::first(voices)) {
        const auto index = static_cast<std::size_t>(voice);
        auto& positions = carryPositions_[index];
        auto& pending = carryPending_[index];
        for (auto running = positions; running != 0; running &= running - 1U) {
            const int position = std::countr_zero(running);
            const auto slot = static_cast<std::size_t>(position);
            const auto bit = std::uint64_t{1} << position;
            auto& carry = carries_[index][slot];
            if ((pending & bit) != 0) {
                carryDelays_[index][slot] -= sampleTime;
                if (carryDelays_[index][slot] < 0.5F * sampleTime) {
                    pending &= ~bit;
                    carry.trigger(carryDurations_[index][slot]);
                }
            }
            if (!carry.process(sampleTime)) {
                if ((pending & bit) == 0) { positions &= ~bit; }
            }
            else if (trackGateOn(chains_[index].route(position, lanes), voice)) {
                sounding |= helper::VoiceMask::of(voice);
            }
        }
        if (positions == 0) { carryVoices_ = carryVoices_.without(helper::VoiceMask::of(voice)); }
    }
    return sounding;
}
