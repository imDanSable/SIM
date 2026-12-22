#include "Spike.hpp"

inline bool Spike::stepPlayhead(int voice, bool restart, bool backward) noexcept
{
    const auto index = static_cast<std::size_t>(voice);
    auto& playhead = playheads_[index];
    const int length = chains_[index].length;
    if (restart) {
        playhead = 0;
        return false;
    }
    const bool wrapped = backward ? playhead == 0 : playhead + 1 == length;
    if (backward) { playhead = playhead <= 0 ? length - 1 : (playhead - 1) % length; }
    else {
        playhead = playhead < 0 ? 0 : (playhead + 1) % length;
    }
    return wrapped;
}

inline void Spike::adoptClockDemand(helper::VoiceMask steps, bool gateConnected) noexcept
{
    const auto demand = adoptStepDemand(steps, gateConnected);
    fractional_ = clockDurationMode() == ClockDurationMode::Fraction;
    measuring_ = fractional_ || observation_.delayConnected() ||
                 wantsGait(demand.gait, GaitX::OUTPUT_PHI) ||
                 (gatePath_ && observation_.repetitionsPatched());
}

Spike::ClockStep Spike::enterClockStep(bool gateConnected, ClockStep step) noexcept
{
    adoptSelectors();
    acquireChains(step.steps, observedGateCount_);
    for (const int voice : step.steps) {
        if (stepPlayhead(voice, step.restarts.has(voice), step.reverse.has(voice))) {
            step.wraps |= helper::VoiceMask::of(voice);
        }
    }
    adoptClockDemand(step.steps, gateConnected);
    return step;
}

void Spike::adoptWidths(int gateCount, bool gateConnected, int voices) noexcept
{
    helper::VoiceMask placed;
    for (int voice = 0; voice < voices; ++voice) {
        if (playheads_[static_cast<std::size_t>(voice)] >= 0) {
            placed |= helper::VoiceMask::of(voice);
        }
    }
    acquireChains(placed, gateCount);
    for (const int voice : placed) {
        const auto index = static_cast<std::size_t>(voice);
        playheads_[index] %= chains_[index].length;
    }
    adoptClockDemand(placed, gateConnected);
    const auto gait = observation_.rightDemand().gait;
    if (gait == 0) { return; }
    placeGait(gait, placed, voices, gateCount);
}
