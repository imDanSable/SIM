#pragma once

#include "../../topology/OutXRoute.hpp"
#include "Phi.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace phi_shared {

inline float shapedInterpolation(float from, float to, float progress, float shape) noexcept
{
    const float unit = std::clamp(progress, 0.0F, 1.0F);
    const float curve = std::clamp(shape, -0.99F, 0.99F);
    float shaped = unit;
    if (curve < -0.005F) { shaped = 1.0F - std::pow(1.0F - unit, 1.0F + curve); }
    else if (curve > 0.005F) {
        shaped = std::pow(unit, 1.0F - curve);
    }
    return from + (to - from) * std::clamp(shaped, 0.0F, 1.0F);
}

}  // namespace phi_shared

inline int Phi::latchModxSelection(int voice,
                                   int freshLength,
                                   bool latchDue,
                                   bool mainDemanded,
                                   bool gateDemanded,
                                   bool& stepRead,
                                   std::uint16_t& enteredVoices) noexcept
{
    const auto index = static_cast<std::size_t>(voice);
    const auto bit = static_cast<std::uint16_t>(1U << voice);
    const auto playhead = playheads_[index];

    auto& state = modVoices_[index];
    if (latchDue || state.selectedPosition < 0) {
        state.controls =
            observation_.acquireModxStep(playhead, mainDemanded, gateDemanded, !stepRead);
        stepRead = true;
        state.selectedPosition = freshLength > 0 ? playhead : 0;
        const float probability = std::clamp(state.controls.probability, 0.0F, 1.0F);
        if (mainDemanded && freshLength > 0 && probability > 0.0F) {
            if (rack::random::uniform() < probability) {
                state.selectedPosition = std::min(
                    static_cast<int>(rack::random::uniform() * freshLength), freshLength - 1);
            }
        }
        if (mainDemanded && state.controls.glideTime > 0.0F) {
            modxGlideVoices_ |= bit;
            modxGlidingVoices_ |= bit;
        }
        else {
            modxGlideVoices_ &= static_cast<std::uint16_t>(~bit);
            modxGlidingVoices_ &= static_cast<std::uint16_t>(~bit);
        }
        if (gateDemanded && state.controls.repetitions > 1) { modxRepeatVoices_ |= bit; }
        else {
            modxRepeatVoices_ &= static_cast<std::uint16_t>(~bit);
        }
        enteredVoices |= bit;
    }
    else if (freshLength > 0 && state.selectedPosition >= freshLength) {
        state.selectedPosition = freshLength - 1;
    }
    return state.selectedPosition;
}

inline int Phi::selectPosition(int voice,
                               int freshLength,
                               bool mainDemanded,
                               Step& step,
                               bool& modxStepRead) noexcept
{
    const auto index = static_cast<std::size_t>(voice);
    const auto bit = static_cast<std::uint16_t>(1U << voice);
    const auto& playhead = playheads_[index];
    if (outxPatched_ && ((step.stepEdges | step.restartVoices) & bit) != 0) {
        outx_.route(voice, freshLength > 0 ? topology::outxOutput(outxPages_, playhead) : -1);
    }
    if (modxIdentity_ == 0) { return playhead; }
    return latchModxSelection(voice, freshLength, (step.modxLatchVoices & bit) != 0, mainDemanded,
                              step.gateDemanded, modxStepRead, step.modxEnteredVoices);
}

inline void Phi::hold(int voice, const topology::ResolvedValue& selected) noexcept
{
    held_[static_cast<std::size_t>(voice)] = selected;
    if (modxIdentity_ != 0) {
        auto& state = modVoices_[static_cast<std::size_t>(voice)];
        if (state.controls.glideTime <= 0.0F) {
            state.published = selected.value;
            state.publicationValid = true;
        }
    }
}

inline std::uint16_t Phi::acquireBaseTrack(int voices, std::uint16_t dueVoices) noexcept
{
    std::uint16_t changedVoices = 0;
    for (int voice = 0; voice < voices; ++voice) {
        const auto bit = static_cast<std::uint16_t>(1U << voice);
        if ((dueVoices & bit) != 0) { continue; }
        const auto index = static_cast<std::size_t>(voice);
        auto tracked = held_[index];
        const float value = tracked.baseStep >= 0 ? observation_.baseValue(tracked.baseStep) : 0.0F;
        if (value == tracked.value) { continue; }
        tracked.value = value;
        hold(voice, tracked);
        changedVoices |= bit;
    }
    return changedVoices;
}

inline void Phi::markWrap(int voice, int freshLength, bool reverse, Step& step) noexcept
{
    const auto index = static_cast<std::size_t>(voice);
    if ((gaitMask_ & (1U << GaitX::OUTPUT_EOC)) != 0 && lengths_[index] == freshLength &&
        playheads_[index] == (reverse ? 0 : freshLength - 1)) {
        step.wrapVoices |= static_cast<std::uint16_t>(1U << voice);
    }
}

inline void Phi::publishMain(const PhiObservation::Sample& sample, const Step& step) noexcept
{
    if (!sample.demanded) { return; }
    const bool widthChanged = sample.voices != publishedMainVoices_;
    const auto publishVoices = step.mainPublishVoices;
    if (modxIdentity_ != 0 && modxGlideVoices_ != 0) {
        std::uint16_t modPublish = static_cast<std::uint16_t>(publishVoices | modxGlidingVoices_);
        for (int voice = 0; voice < sample.voices; ++voice) {
            const auto bit = static_cast<std::uint16_t>(1U << voice);
            if ((modPublish & bit) == 0) { continue; }
            const auto index = static_cast<std::size_t>(voice);
            auto& state = modVoices_[index];
            modulated_[index] = held_[index];
            if ((modxGlideVoices_ & bit) == 0) { continue; }
            const float previous = state.published;
            const float progress = modxProgress(voice);
            const float time = std::clamp(state.controls.glideTime, 0.0F, 1.0F);
            if (!state.publicationValid || state.period <= 0.0F || time <= 0.0F) {
                state.published = held_[index].value;
                state.glideFrom = state.published;
                state.glideStart = progress;
                state.publicationValid = true;
            }
            else {
                if ((step.modxEnteredVoices & bit) != 0) {
                    state.glideFrom = state.published;
                    state.glideStart = progress;
                }
                const float glideProgress = (progress - state.glideStart) / time;
                state.published = phi_shared::shapedInterpolation(
                    state.glideFrom, held_[index].value, glideProgress, state.controls.glideShape);
            }
            modulated_[index].value = state.published;
            if (state.published != previous) { modPublish |= bit; }
            else if ((publishVoices & bit) == 0) {
                modPublish &= static_cast<std::uint16_t>(~bit);
            }
            if (state.period <= 0.0F || progress - state.glideStart >= time) {
                modxGlidingVoices_ &= static_cast<std::uint16_t>(~bit);
            }
        }
        if (widthChanged || modPublish != 0) {
            observation_.publish(sample.voices, modPublish, modulated_, step.checkMainWidth);
            publishedMainVoices_ = sample.voices;
        }
    }
    else if (widthChanged || publishVoices != 0) {
        observation_.publish(sample.voices, publishVoices, held_, step.checkMainWidth);
        publishedMainVoices_ = sample.voices;
    }
}

[[gnu::always_inline]] inline void Phi::publishPhysicalGate(const FinalGate& gate) noexcept
{
    if (gate.voices != publishedGateVoices_) {
        observation_.publishGateChannels(gate.voices);
        publishedGateVoices_ = gate.voices;
    }
    observation_.publishGateVoltages(gate.voices, gate.high);
}

inline void Phi::readGateDemand(Step& step) noexcept
{
    step.physicalGateDemanded = observation_.gateDemanded();
    step.gateDemanded = step.physicalGateDemanded || outxPatched_;
}

inline void Phi::publishGate(const FinalGate& gate, const Step& step) noexcept
{
    if (step.physicalGateDemanded) {
        if (outxPatched_ && outxCut_ && gate.high != 0) {
            FinalGate physical = gate;
            auto high = gate.high;
            while (high != 0) {
                const int voice = std::countr_zero(high);
                high &= static_cast<std::uint16_t>(high - 1U);
                const int output = outx_.output(voice);
                if (output >= 0 &&
                    outxPages_[static_cast<std::size_t>(output / OutX::OUTPUTS_LEN)].cut) {
                    physical.high &= static_cast<std::uint16_t>(~(1U << voice));
                }
            }
            publishPhysicalGate(physical);
        }
        else {
            publishPhysicalGate(gate);
        }
    }
    if (outxPatched_) { outx_.publish(gate.high); }
}
