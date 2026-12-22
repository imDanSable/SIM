#include "PhiShared.hpp"  // IWYU pragma: keep

void Phi::clockSample(const PhiObservation::Sample& sample, Step& step) noexcept
{
    if (step.selectionDueVoices != 0) {
        bool modxStepRead = false;
        observation_.acquire(
            step.selectionDueVoices, sample.demanded, true, true,
            step.stepEdges != 0 || step.structural,
            [&](int voice, int freshLength) noexcept {
                const auto index = static_cast<std::size_t>(voice);
                const auto bit = static_cast<std::uint16_t>(1U << voice);
                auto& playhead = playheads_[index];
                if (freshLength <= 0 || (step.restartVoices & bit) != 0) { playhead = 0; }
                else if ((step.stepEdges & bit) != 0) {
                    const bool reverse = (observation_.reverseNextEdges() & bit) != 0;
                    markWrap(voice, freshLength, reverse, step);
                    playhead = (playhead + (reverse ? freshLength - 1 : 1)) % freshLength;
                }
                else if (playhead >= freshLength) {
                    playhead = 0;
                }
                lengths_[index] = freshLength;
                return selectPosition(voice, freshLength, sample.demanded, step, modxStepRead);
            },
            [&](int voice, const topology::ResolvedValue& selected) noexcept {
                hold(voice, selected);
            });
    }
    step.mainPublishVoices = step.selectionDueVoices;
    step.checkMainWidth = true;
    step.gaitStepVoices = static_cast<std::uint16_t>(
        step.stepEdges | step.restartVoices | (step.structural ? step.selectionDueVoices : 0U));
}
