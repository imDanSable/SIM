#pragma once

#include "../../chain/SequenceObservation.hpp"
#include "../../helpers/SchmittLevels.hpp"

#include <array>
#include <cstdint>

class BankObservation final : public SequenceObservation {
   public:
    struct Controls {
        std::uint16_t latches = 0;
        float low = 0.0F;
        float high = 10.0F;
    };

    BankObservation(Connectable& main,
                    int gateParam,
                    int magnitudeParam,
                    int bipolarParam,
                    int gateLight,
                    int mainOutput) noexcept;

    [[nodiscard]] Controls acquireControls() noexcept;
    void acquireInXGates(std::uint16_t ports, const topology::InXLanes& lanes) noexcept;
    [[nodiscard]] bool inXGate(int port, int channel) noexcept
    {
        return inXGates_[static_cast<std::size_t>(port)][static_cast<std::size_t>(channel)]
            .isHigh();
    }
    void forgetInXGates() noexcept
    { inXGates_ = {}; }
    void publishLights(std::uint16_t latches, std::uint16_t played) noexcept;

   private:
    int gateParam_;
    int magnitudeParam_;
    int bipolarParam_;
    int gateLight_;
    std::array<std::array<rack::dsp::SchmittTrigger, 16>, topology::kMaxInXPorts> inXGates_{};
};
