#include "PhiPhasorShared.hpp"  // IWYU pragma: keep

void Phi::phasorTrack(float sampleTime, bool tick, Step& step) noexcept
{
    const bool rexMoved = (tick && observation_.tickReXKnobs()) || step.nudged;
    auto [sample, gateHigh] = advancePhasor(sampleTime, false, step);
    const auto liveVoices =
        static_cast<std::uint16_t>(((1U << sample.voices) - 1U) & ~step.selectionDueVoices);
    if (observation_.panelTrackChain() && !rexMoved) {
        if (sample.demanded) {
            step.mainPublishVoices |= acquireBaseTrack(sample.voices, step.selectionDueVoices);
        }
    }
    else if (liveVoices != 0) {
        const auto movedVoices = reselectPhasorTrack(liveVoices, sample.demanded, rexMoved, step);
        gateHigh &= static_cast<std::uint16_t>(~movedVoices);
        step.selectionDueVoices |= movedVoices;
        step.gaitStepVoices |= movedVoices;
    }
    step.checkMainWidth = sample.voices != publishedMainVoices_;
    publishPhasor(sample, gateHigh, sampleTime, step);
}
