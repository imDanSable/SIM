#include "SpikeClockShared.hpp"  // IWYU pragma: keep

inline void Spike::publishSampleGate(const SpikeObservation::ClockSample& sample,
                                     bool outDemand,
                                     float sampleTime,
                                     const ClockStep& step) noexcept
{
    if (!gatePath_) { return; }
    if (delayMask_.any()) { settleDelays(sample.voices, step.steps & trainMask_, sampleTime); }
    if (step.steps.any()) { armSteps(step.steps, sampleTime); }
    publishGates(progressPulses(sample.voices, sampleTime), sample.voices, sample.gateConnected,
                 outDemand);
}

void Spike::clockSample(const ProcessArgs& args, Notices notices)
{
    const auto sample = observation_.observeClockSample(args.sampleTime, allowReverse_);
    if (sample.widthsMoved) { noteStructureChange(); }
    ClockStep step = orderClockEvents(sample);

    if (step.steps.any()) { step = enterClockStep(sample.gateConnected, step); }
    const int gateCount = observedGateCount_;
    if (notices.structural()) { adoptWidths(gateCount, sample.gateConnected, sample.voices); }

    measureClock(sample, args.sampleTime);
    const auto demand = observation_.rightDemand();
    publishSampleGate(sample, demand.out, args.sampleTime, step);
    publishGait(demand.gait, sample.voices, gateCount, args.sampleTime, step);
}
