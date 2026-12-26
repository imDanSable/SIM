#pragma once

#include "../../helpers/ResetDetector.hpp"
#include "../../helpers/SchmittLevels.hpp"
#include "../../helpers/VoiceMask.hpp"
#include "../../plugin.hpp"
#include "GrooverBrain.hpp"
#include "GrooverChannel.hpp"
#include "GrooverChoke.hpp"
#include "GrooverPorts.hpp"
#include "SubX.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

class GrooverObservation final : GrooverPorts {
   public:
    static constexpr int kFirstCv = INPUT_START_CV;
    static constexpr int kCvs = INPUTS_LEN - kFirstCv + SubX::INPUTS_LEN;
    static constexpr int subxCv(int input)
    { return INPUTS_LEN + input; }

    enum class Bypass : std::uint8_t { Off, Channel, All };
    struct Values {
        groover::Params params;
        float start = 0.0F;
        float length = 1.0F;
        Bypass swingBypass = Bypass::Off;

        [[nodiscard]] groover::Loop fitLoop(int elapsed, bool playSync, bool measured) noexcept
        {
            const auto loop = groover::Loop::fit(params.bars * params.beats, start, length);
            if (params.swingMode == groover::SwingMode::Beat) {
                params.fitBeatPairs(loop, elapsed, playSync, measured);
            }
            return loop;
        }
    };

    explicit GrooverObservation(Module& module) noexcept : module_(module) {}

    void bindMembers(std::span<Connectable* const> left,
                     std::span<Satellite* const> seated) noexcept;
    void adoptConnections() noexcept;
    [[nodiscard]] bool clockConnected() const noexcept
    { return clock_; }
    [[nodiscard]] int lanes() const noexcept
    { return lanes_; }

    static constexpr int kKnobs = kLayerControls;
    void acquire(int voice) noexcept;
    [[nodiscard]] helper::VoiceMask silencedVoices(int voices) const noexcept;
    [[nodiscard]] bool swingBypassAll() const noexcept
    { return module_.params[PARAM_SWING_BYPASS_ALL].getValue() >= 0.5F; }
    [[nodiscard]] Values resolve(int voice, bool bypassAll) const noexcept;
    [[nodiscard]] std::optional<float> withCv(float value, int input, int voice) const noexcept;

    [[nodiscard]] bool widthMoved() noexcept
    { return module_.inputs[INPUT_CLOCK].getChannels() != lanes_; }

    [[nodiscard]] bool resetEdge() noexcept
    { return reset_ && resetDetector_.edge(module_.inputs[INPUT_RESET]); }
    [[nodiscard]] bool resetInhibited(float sampleTime) noexcept
    { return resetDetector_.inhibited(sampleTime); }

    [[nodiscard]] helper::VoiceMask observeClock(int voices) noexcept
    {
        helper::VoiceMask edges;
        auto& input = module_.inputs[INPUT_CLOCK];
        const int lanes = std::min(lanes_, voices);
        for (int lane = 0; lane < lanes; ++lane) {
            if (clockTriggers_[static_cast<std::size_t>(lane)].process(
                    input.getVoltage(lane), helper::kSchmittLow, helper::kSchmittHigh)) {
                edges |= helper::VoiceMask::of(lane);
            }
        }
        if (lanes_ == 1 && edges.any()) { edges = helper::VoiceMask::first(voices); }
        return edges;
    }

    void publishChannels(int voices, helper::VoiceMask gates) noexcept;

    void publishGate(int voice, bool gate) noexcept
    {
        const float volts = gate ? 10.0F : 0.0F;
        if (gate_) { module_.outputs[OUTPUT_GATE].setVoltage(volts, voice); }
        publishRow(GrooverChannel::OUTPUT_GATE, voice, volts);
    }
    void publishVelocity(int voice, float velocity) noexcept
    {
        if (velocity_) { module_.outputs[OUTPUT_VELOCITY].setVoltage(velocity, voice); }
        publishRow(GrooverChannel::OUTPUT_VELOCITY, voice, velocity);
    }
    void publishDuration(int voice, float duration) noexcept
    {
        if (duration_) { module_.outputs[OUTPUT_DURATION].setVoltage(duration, voice); }
        publishRow(GrooverChannel::OUTPUT_DURATION, voice, duration);
    }

    [[nodiscard]] bool chokes() const noexcept
    { return choke_ != nullptr; }
    [[nodiscard]] helper::VoiceMask chokeTargets(int voice) const noexcept
    { return choke_->targets(voice); }
    [[nodiscard]] float fadeStep() const noexcept
    { return choke_->fadeStep(); }

    [[nodiscard]] bool eocPatched() const noexcept
    { return eoc_ || grooverChannelPatched_[GrooverChannel::OUTPUT_EOC] != 0; }
    [[nodiscard]] bool eobPatched() const noexcept
    { return eob_ || grooverChannelPatched_[GrooverChannel::OUTPUT_EOB] != 0; }
    void publishEob(int voice, float volts) noexcept
    {
        if (eob_) { module_.outputs[OUTPUT_EOB].setVoltage(volts, voice); }
        publishRow(GrooverChannel::OUTPUT_EOB, voice, volts);
    }
    void publishEoc(int voice, float volts) noexcept
    {
        if (eoc_) { module_.outputs[OUTPUT_EOC].setVoltage(volts, voice); }
        publishRow(GrooverChannel::OUTPUT_EOC, voice, volts);
    }

    void publishStep(int voice, int step, int length, int range) noexcept
    {
        const GrooverChannel* grooverChannel = grooverChannels_[static_cast<std::size_t>(voice)];
        if ((grooverChannelPatched_[GrooverChannel::OUTPUT_STEP] >> voice & 1U) == 0) { return; }
        publishRow(GrooverChannel::OUTPUT_STEP, voice,
                   GrooverChannel::currentStepVoltage(grooverChannel->currentStepMapping(), step,
                                                      length, range));
    }

   private:
    void publishRow(int column, int seat, float volts) noexcept
    {
        if ((grooverChannelPatched_[static_cast<std::size_t>(column)] >> seat & 1U) == 0) {
            return;
        }
        grooverChannels_[static_cast<std::size_t>(seat)]->outputs[column].setVoltage(volts);
    }

    Module& module_;
    bool clock_ = false;
    bool reset_ = false;
    bool gate_ = false;
    bool velocity_ = false;
    bool duration_ = false;
    bool eoc_ = false;
    bool eob_ = false;
    SubX* subx_ = nullptr;
    GrooverChoke* choke_ = nullptr;
    std::array<GrooverChannel*, kMaxVoices> grooverChannels_{};
    std::array<std::uint16_t, GrooverChannel::OUTPUTS_LEN> grooverChannelPatched_{};
    std::array<bool, kCvs> cvConnected_{};
    int lanes_ = 0;
    helper::ResetDetector resetDetector_;
    std::array<rack::dsp::SchmittTrigger, kMaxVoices> clockTriggers_{};
    std::array<std::array<float, kMaxVoices>, kCvs> cvs_{};
};
