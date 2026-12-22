#include "Spike.hpp"

bool Spike::skips(float chance) noexcept
{
    if (chance <= 0.0F) { return false; }
    if (chance >= 1.0F) { return true; }
    return random::uniform() < chance;
}

SpikeObservation::RightDemand Spike::adoptStepDemand(helper::VoiceMask steps,
                                                     bool gateConnected) noexcept
{
    if (steps.has(0)) {
        const auto& lanes = observation_.inXLanes();
        displayActive_ = static_cast<std::uint8_t>(chains_[0].route(playheads_[0], lanes).step);
        if (observation_.takeShownGatesStale()) { displayGates_ = chains_[0].played(lanes); }
    }
    const auto demand = observation_.acquireRightDemand();
    if (demand.out) { routeOutSteps(steps); }
    gatePath_ = gateConnected || demand.out;
    return demand;
}

bool Spike::sampleGateOn(const topology::StepRoute& route, int voice) noexcept
{
    if ((route.port < 0 || route.combine) && !observation_.acquireGate(route.step)) {
        return false;
    }
    return route.port < 0 ||
           observation_.acquireInXGate(route.port, route.lane < 0 ? voice : route.lane);
}

Spike::ModxGate Spike::decideModx(ModX& modx, int playhead, bool trains) noexcept
{
    ModxGate result;
    result.controls = observation_.acquireModxStep(modx, playhead);
    result.sustain = result.controls.glideTime > 0.0F;
    result.train = !result.sustain && result.controls.repetitions > 1 && trains;
    result.chance = result.controls.probability;
    if (!result.train || modxChanceMode_ == ModxChanceMode::WholeStep || result.chance >= 1.0F) {
        result.skip = skips(result.chance);
        result.chance = 0.0F;
    }
    return result;
}

void Spike::publishGaitSteps(std::uint8_t demand, helper::VoiceMask voices, int gateCount) noexcept
{
    if (!wantsGait(demand, GaitX::OUTPUT_STEP)) { return; }
    const auto mapping = observation_.gaitStepMapping();
    for (const int voice : voices) {
        const auto index = static_cast<std::size_t>(voice);
        observation_.publishGait(GaitX::OUTPUT_STEP, voice,
                                 GaitX::currentStepVoltage(mapping, playheads_[index],
                                                           chains_[index].length, gateCount));
    }
}

void Spike::enterGaitSteps(std::uint8_t demand,
                           helper::VoiceMask steps,
                           helper::VoiceMask wraps,
                           int voices,
                           int gateCount) noexcept
{
    observation_.publishGaitChannels(voices);
    publishGaitSteps(demand, steps, gateCount);
    if (wantsGait(demand, GaitX::OUTPUT_PHI)) {
        for (const int voice : steps) {
            gaitOrigins_[static_cast<std::size_t>(voice)] = clockTime_;
        }
    }
    if (wantsGait(demand, GaitX::OUTPUT_EOC)) { armEoc(wraps); }
}

void Spike::armEoc(helper::VoiceMask wraps) noexcept
{
    for (const int voice : wraps) {
        gaitPulses_[static_cast<std::size_t>(voice)].trigger(1e-3F);
        observation_.publishGait(GaitX::OUTPUT_EOC, voice, 10.0F);
    }
    eocHigh_ |= wraps;
}

void Spike::routeOutSteps(helper::VoiceMask steps) noexcept
{
    outx_.widen(observation_.voices());
    helper::VoiceMask cut;
    for (const int voice : steps) {
        const auto route = observation_.outRoute(playheads_[static_cast<std::size_t>(voice)]);
        outx_.route(voice, route.output);
        if (route.cut) { cut |= helper::VoiceMask::of(voice); }
    }
    outCut_ = outCut_.without(steps) | cut;
}

void Spike::followTrackDisplay(bool active) noexcept
{
    const auto& lanes = observation_.inXLanes();
    if (active) {
        const auto gate = static_cast<std::uint8_t>(chains_[0].route(playheads_[0], lanes).step);
        if (gate != displayActive_) { displayActive_ = gate; }
    }
    if (observation_.takeShownGatesStale()) { displayGates_ = chains_[0].played(lanes); }
}

void Spike::placeGait(std::uint8_t demand,
                      helper::VoiceMask voices,
                      int count,
                      int gateCount) noexcept
{
    if (demand == 0) { return; }
    observation_.publishGaitChannels(count);
    publishGaitSteps(demand, voices, gateCount);
}
