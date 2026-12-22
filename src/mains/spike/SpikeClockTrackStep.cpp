#include "Spike.hpp"

Spike::ClockStep Spike::enterClockTrackStep(bool gateConnected, ClockStep step) noexcept
{
    for (const int voice : step.steps.without(sustainMask_)) {
        const auto index = static_cast<std::size_t>(voice);
        const auto bit = helper::VoiceMask::of(voice);
        auto& pulse = pulses_[index];
        const int position = playheads_[index];
        const auto slot = static_cast<std::size_t>(position);
        if (position >= 0 && pulse.isHigh()) {
            carries_[index][slot].trigger(pulse.remaining);
            carryPositions_[index] |= std::uint64_t{1} << position;
            carryVoices_ |= bit;
        }
        if (position >= 0 && delayMask_.without(trainMask_).has(voice)) {
            const auto positionBit = std::uint64_t{1} << position;
            if ((carryPending_[index] & positionBit) == 0 ||
                delays_[index] < carryDelays_[index][slot]) {
                carryDelays_[index][slot] = delays_[index];
                carryDurations_[index][slot] = pendingDurations_[index];
            }
            carryPending_[index] |= positionBit;
            carryPositions_[index] |= std::uint64_t{1} << position;
            carryVoices_ |= bit;
            delayMask_ = delayMask_.without(bit);
        }
        pulse.reset();
    }
    return enterClockStep(gateConnected, step);
}

void Spike::followTrackChains(int gateCount, int voices, helper::VoiceMask entered) noexcept
{
    helper::VoiceMask placed;
    std::array<std::uint8_t, kMaxVoices> lengths{};
    for (int voice = 0; voice < voices; ++voice) {
        const auto index = static_cast<std::size_t>(voice);
        if (playheads_[index] < 0) { continue; }
        placed |= helper::VoiceMask::of(voice);
        lengths[index] = chains_[index].length;
    }
    const auto due = (placed | helper::VoiceMask::of(0)).without(entered);
    if (!due.any()) { return; }
    observation_.acquireReXChains(due, gateCount, chains_);
    helper::VoiceMask moved;
    for (const int voice : placed.without(entered)) {
        const auto index = static_cast<std::size_t>(voice);
        if (chains_[index].length == lengths[index]) { continue; }
        moved |= helper::VoiceMask::of(voice);
        playheads_[index] %= chains_[index].length;
    }
    followTrackDisplay(due.has(0) && placed.has(0));
    if (moved.any()) { publishGaitSteps(observation_.rightDemand().gait, moved, gateCount); }
}
