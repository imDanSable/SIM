#include "Spike.hpp"

void Spike::restartPhasor(int voices, bool connectEnds) noexcept
{
    phasorGates_ = {};
    for (auto& driver : phasorVoices_) {
        driver.restart();
    }
    if (!rebaseOnReset_) { return; }
    for (int voice = 0; voice < voices; ++voice) {
        phasorVoices_[static_cast<std::size_t>(voice)].rebaseAt(observation_.driverVoltage(voice),
                                                                connectEnds);
    }
}

helper::VoiceMask Spike::offsetPhasor(helper::VoiceMask edges, bool connectEnds) noexcept
{
    helper::VoiceMask shifted;
    for (const int voice : edges) {
        const auto index = static_cast<std::size_t>(voice);
        if (phasorVoices_[index].shift(observation_.nextEdgeVoltage(voice), chains_[index].length,
                                       connectEnds)) {
            shifted |= helper::VoiceMask::of(voice);
        }
    }
    return shifted;
}

void Spike::placePhasor(int voice, bool stepped, bool connectEnds) noexcept
{
    const auto index = static_cast<std::size_t>(voice);
    const int length = chains_[index].length;
    auto& driver = phasorVoices_[index];
    driver.fit(length);
    const auto position = phasorPosition(voice, length, connectEnds);
    playheads_[index] = position.step;
    driver.place(position, stepped);
}

helper::VoiceMask Spike::enterPhasorSteps(helper::VoiceMask steps,
                                          int voices,
                                          bool gateConnected) noexcept
{
    const int gateCount = observedGateCount_;
    const bool connectEnds = connectEnds_;
    acquireChains(steps, gateCount);
    helper::VoiceMask stepped;
    for (const int voice : steps) {
        const auto index = static_cast<std::size_t>(voice);
        if (playheads_[index] >= 0) { stepped |= helper::VoiceMask::of(voice); }
        phasorGates_[index].left = playheads_[index];
        placePhasor(voice, stepped.has(voice), connectEnds);
    }
    const auto demand = adoptStepDemand(steps, gateConnected);
    placeGait(demand.gait, steps, voices, gateCount);
    return stepped;
}

void Spike::reselectPhasor(helper::VoiceMask due,
                           int voices,
                           bool gateConnected,
                           int gateCount,
                           bool structural) noexcept
{
    helper::VoiceMask moved = due;
    if (structural) { acquireChains(due, gateCount); }
    else {
        std::array<std::uint8_t, kMaxVoices> lengths{};
        for (const int voice : due) {
            lengths[static_cast<std::size_t>(voice)] =
                chains_[static_cast<std::size_t>(voice)].length;
        }
        observation_.acquireReXChains(due, gateCount, chains_);
        moved = {};
        for (const int voice : due) {
            const auto index = static_cast<std::size_t>(voice);
            if (chains_[index].length != lengths[index]) { moved |= helper::VoiceMask::of(voice); }
        }
        if (!moved.any()) { return; }
    }
    const bool connectEnds = connectEnds_;
    for (const int voice : moved) {
        placePhasor(voice, false, connectEnds);
        phasorGates_[static_cast<std::size_t>(voice)] = {};
    }
    const auto demand = adoptStepDemand(moved, gateConnected);
    placeGait(demand.gait, moved, voices, gateCount);
}

void Spike::armPhasorGates(helper::VoiceMask entered, helper::VoiceMask stepped) noexcept
{
    for (const int voice : entered) {
        auto& gate = phasorGates_[static_cast<std::size_t>(voice)];
        const float carry = stepped.has(voice) ? gate.end - 1.0F : 0.0F;
        gate = PhasorGate{};
        gate.carry = carry;
    }
    if (!gatePath_ || !stepped.any()) { return; }
    ModX* const modx = observation_.beginModxStep();
    float knob = -1.0F;
    for (const int voice : stepped) {
        const auto index = static_cast<std::size_t>(voice);
        const auto route = chains_[index].route(playheads_[index], observation_.inXLanes());
        if (sampleGateOn(route, voice)) { armPhasorWindow(modx, voice, route.step, knob); }
    }
}

void Spike::armTrackPhasorGates(helper::VoiceMask entered, helper::VoiceMask stepped) noexcept
{
    const auto& lanes = observation_.inXLanes();
    for (const int voice : entered) {
        const auto index = static_cast<std::size_t>(voice);
        auto& gate = phasorGates_[index];
        const int left = gate.left;
        const bool carries = stepped.has(voice) && gate.window == PhasorWindow::Live && left >= 0 &&
                             observation_.delaySourced(chains_[index].route(left, lanes).step);
        gate = PhasorGate{};
        gate.carryFrom = carries ? left : -1;
    }
    if (!gatePath_ || !stepped.any()) { return; }
    ModX* const modx = observation_.beginModxStep();
    for (const int voice : stepped) {
        const auto index = static_cast<std::size_t>(voice);
        auto& gate = phasorGates_[index];
        gate.window = PhasorWindow::Live;
        if (modx == nullptr) { continue; }
        const auto modulated = decideModx(*modx, playheads_[index], true);
        if (modulated.skip) { gate.window = PhasorWindow::Off; }
        else if (modulated.sustain || modulated.train) {
            gate.window = PhasorWindow::Whole;
            if (modulated.train) {
                gate.ratchets = modulated.controls;
                gate.chance = modulated.chance;
            }
        }
    }
}

void Spike::armPhasorWindow(ModX* modx, int voice, int gate, float& knob) noexcept
{
    const auto index = static_cast<std::size_t>(voice);
    auto& window = phasorGates_[index];
    if (modx != nullptr) {
        const auto modulated = decideModx(*modx, playheads_[index], true);
        if (modulated.skip) { return; }
        if (modulated.sustain || modulated.train) {
            window.end = 1.0F;
            if (modulated.train) {
                window.ratchets = modulated.controls;
                window.chance = modulated.chance;
            }
            return;
        }
    }
    if (knob < 0.0F) { knob = observation_.gateDuration(); }
    window.delay = observation_.delayFraction(gate);
    window.end = windowEnd(window.delay, knob + observation_.durationCv(gate));
}

void Spike::drawRatchet(PhasorGate& gate, std::uint16_t ratchet) noexcept
{
    gate.drawn |= ratchet;
    if (skips(gate.chance)) { gate.skipped |= ratchet; }
}
