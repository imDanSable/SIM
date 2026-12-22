#include "PhiShared.hpp"  // IWYU pragma: keep

void Phi::clockTrack(const PhiObservation::Sample& sample, Step& step) noexcept
{
    const bool rexMoved = (controlsDue() && observation_.tickReXKnobs()) || step.nudged;
    const auto activeVoices = static_cast<std::uint16_t>((1U << sample.voices) - 1U);
    const bool mainDemanded = sample.demanded;
    const bool following = mainDemanded || (gaitMask_ & (1U << GaitX::OUTPUT_STEP)) != 0;
    bool baseValues = false;
    if (following) {
        if (observation_.bareChain()) { baseValues = true; }
        else {
            const bool panel = observation_.panelTrackChain();
            baseValues = panel;
            if (!panel || rexMoved) { step.selectionDueVoices |= activeVoices; }
        }
    }
    std::uint16_t changedVoices = 0;
    if (step.selectionDueVoices != 0) {
        bool modxStepRead = false;
        observation_.acquire(
            step.selectionDueVoices, sample.demanded,
            !following || rexMoved || step.initialize || step.stepEdges != 0 ||
                step.restartVoices != 0,
            false, step.stepEdges != 0 || step.structural,
            [&](int voice, int freshLength) noexcept {
                const auto index = static_cast<std::size_t>(voice);
                const auto bit = static_cast<std::uint16_t>(1U << voice);
                auto& playhead = playheads_[index];
                if (freshLength <= 0 || (step.restartVoices & bit) != 0) { playhead = 0; }
                else if ((step.stepEdges & bit) != 0) {
                    const bool reverse = (observation_.reverseNextEdges() & bit) != 0;
                    markWrap(voice, freshLength, reverse, step);
                    if (playhead >= freshLength) { playhead = freshLength - 1; }
                    playhead = (playhead + (reverse ? freshLength - 1 : 1)) % freshLength;
                }
                else if (playhead >= freshLength) {
                    playhead = freshLength - 1;
                }
                lengths_[index] = freshLength;
                return selectPosition(voice, freshLength, sample.demanded, step, modxStepRead);
            },
            [&](int voice, const topology::ResolvedValue& selected) noexcept {
                if (mainDemanded &&
                    selected.value != held_[static_cast<std::size_t>(voice)].value) {
                    changedVoices |= static_cast<std::uint16_t>(1U << voice);
                }
                hold(voice, selected);
            });
    }
    if (mainDemanded && baseValues) {
        changedVoices |= acquireBaseTrack(sample.voices, step.selectionDueVoices);
    }

    const bool widthChanged = sample.voices != publishedMainVoices_;
    step.mainPublishVoices =
        mainDemanded ? static_cast<std::uint16_t>(changedVoices | (widthChanged ? activeVoices : 0))
                     : step.selectionDueVoices;
    step.checkMainWidth = !mainDemanded || widthChanged;
    step.gaitStepVoices = activeVoices;
}
