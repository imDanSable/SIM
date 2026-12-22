#pragma once

#include "PhiShared.hpp"

inline bool Phi::phasorGateOpen(int voice, float progress, bool repeats) noexcept
{
    const auto index = static_cast<std::size_t>(voice);
    if (progress >= phasorGateDurations_[index]) {
        phasorGateDurations_[index] = 0.0F;
        return false;
    }
    return !repeats || ModX::repetitionOpen(modVoices_[index].controls, progress);
}

inline phasor::Position Phi::phasorPosition(int voice, int length, bool connectEnds) noexcept
{
    return phasorVoices_[static_cast<std::size_t>(voice)].locate(
        observation_.driverVoltage<INPUT_CLOCK>(voice), length, connectEnds);
}

[[gnu::always_inline]] inline Phi::PhasorStart Phi::advancePhasor(float sampleTime,
                                                                  bool sampleHold,
                                                                  Step& step) noexcept
{
    const auto sample =
        observation_.observePhasor<INPUT_CV, INPUT_CLOCK, INPUT_NEXT, INPUT_RST>(sampleTime);
    if (sample.widthsMoved) { noteStructureChange(); }
    if ((sample.widthsMoved || step.structural) && outxPatched_) { outx_.widen(sample.voices); }
    const auto activeVoices = static_cast<std::uint16_t>((1U << sample.voices) - 1U);
    const bool connectEnds = connectEnds_;
    const bool eoc = (gaitMask_ & (1U << GaitX::OUTPUT_EOC)) != 0;
    const auto repeatVoices = modxIdentity_ != 0 ? modxRepeatVoices_ : std::uint16_t{0};
    readGateDemand(step);

    std::uint16_t gateHigh = 0;
    if (sample.resetEdge) {
        restartPhasor(sample.voices, connectEnds);
        step.restartVoices = activeVoices;
        restartModx(sample.voices, activeVoices);
    }
    else {
        const auto jumpVoices =
            sample.nextEdges != 0 ? offsetPhasor(sample, connectEnds) : std::uint16_t{0};
        for (int voice = 0; voice < sample.voices; ++voice) {
            const auto index = static_cast<std::size_t>(voice);
            const auto bit = static_cast<std::uint16_t>(1U << voice);
            const int length = lengths_[index];
            auto& driver = phasorVoices_[index];
            const auto moved =
                driver.advance(phasorPosition(voice, length, connectEnds), length,
                               playheads_[index], (jumpVoices & bit) != 0, eoc, sampleHold);
            if (moved.wrapped) { step.wrapVoices |= bit; }
            if (moved.enters) {
                step.stepEdges |= bit;
                continue;
            }
            if (!step.gateDemanded) { continue; }
            if (phasorGateOpen(voice, driver.progress, (repeatVoices & bit) != 0)) {
                gateHigh |= bit;
            }
        }
    }

    step.selectionDueVoices = static_cast<std::uint16_t>(step.stepEdges | step.restartVoices);
    const bool mainUnpublished = sample.demanded && publishedMainVoices_ <= 0;
    if (step.structural || mainUnpublished) { step.selectionDueVoices |= activeVoices; }
    step.modxLatchVoices = static_cast<std::uint16_t>(step.stepEdges | step.restartVoices |
                                                      (mainUnpublished ? activeVoices : 0U));
    if (step.selectionDueVoices != 0) {
        gateHigh = static_cast<std::uint16_t>(
            (gateHigh & ~step.selectionDueVoices) |
            enterPhasorSteps(sample, step.selectionDueVoices, sampleHold, connectEnds, step));
    }
    step.mainPublishVoices = step.selectionDueVoices;
    step.checkMainWidth = true;
    step.gaitStepVoices = step.selectionDueVoices;
    return {sample, gateHigh};
}

[[gnu::always_inline]] inline void Phi::publishPhasor(const PhiObservation::Sample& sample,
                                                      std::uint16_t gateHigh,
                                                      float sampleTime,
                                                      const Step& step) noexcept
{
    const auto& consumers = observation_.rightConsumers();

    if (sample.demanded && modxIdentity_ != 0 && modxGlideVoices_ != 0) {
        for (int voice = 0; voice < sample.voices; ++voice) {
            const auto bit = static_cast<std::uint16_t>(1U << voice);
            if ((modxGlideVoices_ & bit) == 0) { continue; }
            auto& state = modVoices_[static_cast<std::size_t>(voice)];
            state.elapsed = phasorVoices_[static_cast<std::size_t>(voice)].progress;
            if (state.elapsed <
                state.glideStart + std::clamp(state.controls.glideTime, 0.0F, 1.0F)) {
                modxGlidingVoices_ |= bit;
            }
        }
    }
    publishMain(sample, step);
    if (step.gateDemanded) { publishGate({sample.voices, gateHigh}, step); }
    if (gaitMask_ != 0) {
        publishGait(*consumers.gait, sample, sampleTime, step);
        if ((gaitMask_ & (1U << GaitX::OUTPUT_PHI)) != 0) {
            for (int voice = 0; voice < sample.voices; ++voice) {
                consumers.gait->publishVoltage(
                    GaitX::OUTPUT_PHI, voice,
                    10.0F * phasorVoices_[static_cast<std::size_t>(voice)].progress);
            }
        }
    }
}
