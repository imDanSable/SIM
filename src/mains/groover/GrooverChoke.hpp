#pragma once

#include "../../helpers/VoiceMask.hpp"
#include "../../topology/Connectable.hpp"
#include "GrooverPorts.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

class GrooverObservation;

struct GrooverChoke : Connectable {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::GrooverChoke;
    static constexpr int kChannels = GrooverPorts::kMaxVoices;

    enum ParamId { PARAM_SLEW, PARAMS_LEN };
    enum InputId { INPUTS_LEN };
    enum OutputId { OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    GrooverChoke();

    [[nodiscard]] helper::VoiceMask targets(int choker) const noexcept
    { return targets_[static_cast<std::size_t>(choker)]; }
    void toggle(int choker, int target) noexcept
    {
        if (choker == target) { return; }
        auto& targets = targets_[static_cast<std::size_t>(choker)];
        targets = targets ^ helper::VoiceMask::of(target);
    }

    json_t* dataToJson() override;
    void dataFromJson(json_t* root) override;
    void onReset(const ResetEvent& event) override;
    void onSampleRateChange(const SampleRateChangeEvent& event) override
    { sampleRate_ = event.sampleRate; }

    static constexpr float kSlewMs = 200.0F;
    [[nodiscard]] static constexpr float slewMs(float turn) noexcept
    { return kSlewMs * turn * turn * turn; }

    void process(const ProcessArgs&) override {}

   private:
    friend class GrooverObservation;
    [[nodiscard]] float fadeStep() noexcept
    {
        const float samples = slewMs(params[PARAM_SLEW].getValue()) * 0.001F * sampleRate_;
        return 10.0F / std::max(samples, 1.0F);
    }

    std::array<helper::VoiceMask, kChannels> targets_{};
    float sampleRate_ = 48000.0F;
};
