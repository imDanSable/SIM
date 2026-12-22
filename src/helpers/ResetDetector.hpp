#pragma once

#include "SchmittLevels.hpp"

#include <rack.hpp>

namespace helper {

inline constexpr float kResetWindowSeconds = 1e-3F;

class ResetDetector final {
   public:
    [[nodiscard]] bool edge(rack::engine::Input& input) noexcept
    {
        const bool edge = trigger_.process(input.getVoltage(), kSchmittLow, kSchmittHigh);
        if (edge) { inhibit_.trigger(kResetWindowSeconds); }
        return edge;
    }

    [[nodiscard]] bool inhibited(float sampleTime) noexcept
    { return inhibit_.process(sampleTime); }

    void forgetLevel() noexcept
    { trigger_.reset(); }

    void reset() noexcept
    {
        trigger_.reset();
        inhibit_.reset();
    }

   private:
    rack::dsp::SchmittTrigger trigger_{};
    rack::dsp::PulseGenerator inhibit_{};
};

}  // namespace helper
