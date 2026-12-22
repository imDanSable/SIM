#include "SpikeOutput.hpp"  // IWYU pragma: keep

inline bool Spike::ratchetOpen(PhasorGate& gate, float progress) noexcept
{
    const int count = gate.ratchets.repetitions;
    if (count <= 1) { return true; }
    if (gate.chance > 0.0F) {
        const int ratchet =
            std::min(static_cast<int>(progress * static_cast<float>(count)), count - 1);
        const auto bit = static_cast<std::uint16_t>(1U << ratchet);
        if ((gate.drawn & bit) == 0) { drawRatchet(gate, bit); }
        if ((gate.skipped & bit) != 0) { return false; }
    }
    return ModX::repetitionOpen(gate.ratchets, progress);
}

[[gnu::always_inline]] inline Spike::PhasorStep Spike::advancePhasor(
    const SpikeObservation::PhasorSample& sample,
    std::uint8_t gaitDemand,
    Notices notices,
    bool wrapEnters) noexcept
{
    const bool connectEnds = connectEnds_;
    const bool eoc = wantsGait(gaitDemand, GaitX::OUTPUT_EOC);
    PhasorStep step;
    if (sample.resetEdge) {
        restartPhasor(sample.voices, connectEnds);
        step.steps = helper::VoiceMask::first(sample.voices);
    }
    else {
        const auto shifted = sample.nextEdges.any() ? offsetPhasor(sample.nextEdges, connectEnds)
                                                    : helper::VoiceMask{};
        for (int voice = 0; voice < sample.voices; ++voice) {
            const auto index = static_cast<std::size_t>(voice);
            const auto bit = helper::VoiceMask::of(voice);
            const int length = chains_[index].length;
            const auto moved = phasorVoices_[index].advance(
                phasorPosition(voice, length, connectEnds), length, playheads_[index],
                shifted.has(voice), eoc, wrapEnters);
            if (moved.wrapped) { step.wraps |= bit; }
            if (moved.enters) { step.steps |= bit; }
        }
    }
    if (step.steps.any()) {
        step.stepped = enterPhasorSteps(step.steps, sample.voices, sample.gateConnected);
    }
    if (notices.structural()) {
        reselectPhasor(helper::VoiceMask::first(sample.voices).without(step.steps), sample.voices,
                       sample.gateConnected, observedGateCount_, true);
    }
    return step;
}

[[gnu::always_inline]] inline void Spike::publishPhasor(
    const SpikeObservation::PhasorSample& sample,
    SpikeObservation::RightDemand demand,
    const PhasorStep& step,
    float sampleTime) noexcept
{
    if (gatePath_) { publishGates(step.high, sample.voices, sample.gateConnected, demand.out); }
    if (demand.gait == 0) { return; }
    if (wantsGait(demand.gait, GaitX::OUTPUT_PHI)) {
        for (int voice = 0; voice < sample.voices; ++voice) {
            observation_.publishGait(
                GaitX::OUTPUT_PHI, voice,
                10.0F * phasorVoices_[static_cast<std::size_t>(voice)].progress);
        }
    }
    if (step.wraps.any()) { armEoc(step.wraps); }
    progressEoc(sampleTime);
}

void Spike::phasorSample(const ProcessArgs& args, Notices notices)
{
    if (controlsDue()) { adoptSelectors(); }
    const auto sample = observation_.observePhasor(args.sampleTime);
    if (sample.widthsMoved) { noteStructureChange(); }
    const auto demand = observation_.rightDemand();
    PhasorStep step = advancePhasor(sample, demand.gait, notices, true);
    if (step.steps.any()) { armPhasorGates(step.steps, step.stepped); }
    if (gatePath_) {
        for (int voice = 0; voice < sample.voices; ++voice) {
            const auto index = static_cast<std::size_t>(voice);
            const float progress = phasorVoices_[index].progress;
            auto& gate = phasorGates_[index];
            const bool own =
                progress >= gate.delay && progress < gate.end && ratchetOpen(gate, progress);
            if (own || progress < gate.carry) { step.high |= helper::VoiceMask::of(voice); }
        }
    }
    publishPhasor(sample, demand, step, args.sampleTime);
}

bool Spike::trackPhasorGateHigh(int voice, float progress) noexcept
{
    const auto index = static_cast<std::size_t>(voice);
    auto& gate = phasorGates_[index];
    const auto route = chains_[index].route(playheads_[index], observation_.inXLanes());
    const int lane = route.lane < 0 ? voice : route.lane;
    const bool level = route.port >= 0 && observation_.acquireInXGate(route.port, lane);
    bool open = false;
    if (gate.window == PhasorWindow::Whole) {
        open = progress < 1.0F && ratchetOpen(gate, progress);
    }
    else if (gate.window == PhasorWindow::Live) {
        const float delay = observation_.delayFraction(route.step);
        const float cv = observation_.durationCv(route.step);
        open = progress >= delay && progress < windowEnd(delay, trackKnob_ + cv);
    }
    const bool sounding = open && routeGateOn(route, level);
    if (gate.carryFrom < 0) { return sounding; }
    const auto left = chains_[index].route(gate.carryFrom, observation_.inXLanes());
    const int leftLane = left.lane < 0 ? voice : left.lane;
    const bool shared = left.port == route.port && leftLane == lane;
    const bool leftLevel =
        left.port >= 0 && (shared ? level : observation_.acquireInXGate(left.port, leftLane));
    if (sounding) { return true; }
    if (!routeGateOn(left, leftLevel)) { return false; }
    const float delay = observation_.delayFraction(left.step);
    const float cv = observation_.durationCv(left.step);
    return progress < windowEnd(delay, trackKnob_ + cv) - 1.0F;
}

void Spike::phasorTrack(const ProcessArgs& args, Notices notices, bool nudged)
{
    const bool tick = controlsDue();
    if (tick) { adoptSelectors(); }
    const bool rexMoved = (tick && tickTrack()) || nudged;
    const auto sample = observation_.observePhasor(args.sampleTime);
    if (sample.widthsMoved) { noteStructureChange(); }
    const auto demand = observation_.rightDemand();
    PhasorStep step = advancePhasor(sample, demand.gait, notices, false);
    if (step.steps.any()) { armTrackPhasorGates(step.steps, step.stepped); }
    const bool rexLive = rexMoved || observation_.reXCvPatched();
    if (rexLive && !notices.structural()) {
        reselectPhasor(helper::VoiceMask::first(sample.voices).without(step.steps), sample.voices,
                       sample.gateConnected, observedGateCount_, false);
    }
    if (rexLive && sample.voices > 0 && !step.steps.has(0)) {
        followTrackDisplay(playheads_[0] >= 0);
    }
    if (gatePath_) {
        for (int voice = 0; voice < sample.voices; ++voice) {
            if (trackPhasorGateHigh(voice,
                                    phasorVoices_[static_cast<std::size_t>(voice)].progress)) {
                step.high |= helper::VoiceMask::of(voice);
            }
        }
    }
    publishPhasor(sample, demand, step, args.sampleTime);
}
