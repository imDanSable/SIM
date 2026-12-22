#include "PhiPhasorShared.hpp"  // IWYU pragma: keep

void Phi::placePhasor(int voice, int freshLength, bool stepped, bool connectEnds) noexcept
{
    const auto index = static_cast<std::size_t>(voice);
    lengths_[index] = freshLength;
    phasorVoices_[index].fit(freshLength);
    const auto position = phasorPosition(voice, freshLength, connectEnds);
    playheads_[index] = position.step;
    phasorVoices_[index].place(position, stepped);
}

std::uint16_t Phi::enterPhasorSteps(const PhiObservation::Sample& sample,
                                    std::uint16_t dueVoices,
                                    bool readKnobs,
                                    bool connectEnds,
                                    Step& step) noexcept
{
    float gateDuration = -1.0F;
    const auto steppedVoices =
        static_cast<std::uint16_t>((step.stepEdges | step.restartVoices) & dueVoices);
    if (outxPatched_ && steppedVoices != 0) { latchOutxModes(step); }
    std::uint16_t gateHigh = 0;
    bool modxStepRead = false;
    observation_.acquire(
        dueVoices, sample.demanded, true, readKnobs,
        (step.stepEdges & dueVoices) != 0 || step.structural,
        [&](int voice, int freshLength) noexcept {
            const auto index = static_cast<std::size_t>(voice);
            const auto bit = static_cast<std::uint16_t>(1U << voice);
            const bool stepped = (step.stepEdges & bit) != 0;
            placePhasor(voice, freshLength, stepped, connectEnds);
            const int selected =
                selectPosition(voice, freshLength, sample.demanded, step, modxStepRead);
            modVoices_[index].period = 1.0F;
            phasorGateDurations_[index] = 0.0F;
            if (stepped && step.gateDemanded) {
                const bool repeats = modxIdentity_ != 0 && (modxRepeatVoices_ & bit) != 0;
                if (!repeats && gateDuration < 0.0F) {
                    gateDuration = observation_.gateDuration(PARAM_GATE_DURATION);
                }
                phasorGateDurations_[index] = repeats ? 1.0F : gateDuration;
                if (!repeats || phasorGateOpen(voice, phasorVoices_[index].progress, true)) {
                    gateHigh |= bit;
                }
            }
            return selected;
        },
        [&](int voice, const topology::ResolvedValue& selected) noexcept {
            hold(voice, selected);
        });
    return gateHigh;
}

void Phi::restartPhasor(int voices, bool connectEnds) noexcept
{
    phasorGateDurations_ = {};
    for (auto& driver : phasorVoices_) {
        driver.restart();
    }
    if (!rebaseOnReset_) { return; }
    for (int voice = 0; voice < voices; ++voice) {
        phasorVoices_[static_cast<std::size_t>(voice)].rebaseAt(
            observation_.driverVoltage<INPUT_CLOCK>(voice), connectEnds);
    }
}

std::uint16_t Phi::offsetPhasor(const PhiObservation::Sample& sample, bool connectEnds) noexcept
{
    std::uint16_t shifted = 0;
    for (int voice = 0; voice < sample.voices; ++voice) {
        const auto index = static_cast<std::size_t>(voice);
        const int length = lengths_[index];
        if ((sample.nextEdges & (1U << voice)) == 0 || length <= 0) { continue; }
        if (phasorVoices_[index].shift(observation_.nextVoltage<INPUT_NEXT>(voice), length,
                                       connectEnds)) {
            shifted |= static_cast<std::uint16_t>(1U << voice);
        }
    }
    return shifted;
}

std::uint16_t Phi::reselectPhasorTrack(std::uint16_t liveVoices,
                                       bool demanded,
                                       bool rexMoved,
                                       Step& step) noexcept
{
    const bool connectEnds = connectEnds_;
    std::uint16_t movedVoices = 0;
    bool modxStepRead = false;
    observation_.acquire(
        liveVoices, demanded, rexMoved, false, false,
        [&](int voice, int freshLength) noexcept {
            const auto index = static_cast<std::size_t>(voice);
            const auto bit = static_cast<std::uint16_t>(1U << voice);
            if (freshLength != lengths_[index]) {
                placePhasor(voice, freshLength, false, connectEnds);
                phasorGateDurations_[index] = 0.0F;
                movedVoices |= bit;
            }
            return selectPosition(voice, freshLength, demanded, step, modxStepRead);
        },
        [&](int voice, const topology::ResolvedValue& selected) noexcept {
            if (selected.value != held_[static_cast<std::size_t>(voice)].value) {
                step.mainPublishVoices |= static_cast<std::uint16_t>(1U << voice);
            }
            hold(voice, selected);
        });
    return movedVoices;
}
