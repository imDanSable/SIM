#include "SpikeClockShared.hpp"  // IWYU pragma: keep

inline void Spike::publishTrackGate(const SpikeObservation::ClockSample& sample,
                                    bool outDemand,
                                    float sampleTime,
                                    const ClockStep& step) noexcept
{
    if (!gatePath_) { return; }
    if (step.steps.any()) { armTrackSteps(step.steps, sampleTime); }
    auto high = progressPulses(sample.voices, sampleTime);
    if (high.any() || carryVoices_.any()) { high = soundingGates(high, sample.voices, sampleTime); }
    publishGates(high, sample.voices, sample.gateConnected, outDemand);
}

void Spike::clockTrack(const ProcessArgs& args, Notices notices, bool nudged)
{
    const bool rexMoved = (controlsDue() && tickTrack()) || nudged;
    const auto sample = observation_.observeClockSample(args.sampleTime, allowReverse_);
    if (sample.widthsMoved) { noteStructureChange(); }
    ClockStep step = orderClockEvents(sample);
    if (gatePath_ && delayMask_.any()) { settleDelays(sample.voices, step.steps, args.sampleTime); }
    if (step.steps.any()) { step = enterClockTrackStep(sample.gateConnected, step); }
    const int gateCount = observedGateCount_;
    if (notices.structural()) { adoptWidths(gateCount, sample.gateConnected, sample.voices); }
    if (rexMoved || observation_.reXCvPatched()) {
        followTrackChains(gateCount, sample.voices, step.steps);
    }

    measureClock(sample, args.sampleTime);
    const auto demand = observation_.rightDemand();
    publishTrackGate(sample, demand.out, args.sampleTime, step);
    publishGait(demand.gait, sample.voices, gateCount, args.sampleTime, step);
}
