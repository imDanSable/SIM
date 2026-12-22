#pragma once

#include "../expanders/outx/OutX.hpp"
#include "../topology/OutXRoute.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace chain {

class OutXGates final {
   public:
    using Members = std::array<OutX*, topology::kMaxOutXPages>;

    explicit OutXGates(const Members& members) noexcept : members_(members) {}

    void route(int voice, int output) noexcept
    {
        const auto bit = static_cast<std::uint16_t>(1U << voice);
        const auto index = static_cast<std::size_t>(voice);
        if ((high_ & bit) != 0) { setLane(outputs_[index], voice, 0.0F); }
        high_ &= static_cast<std::uint16_t>(~bit);
        if (output < 0) { routed_ &= static_cast<std::uint16_t>(~bit); }
        else {
            outputs_[index] = static_cast<std::uint8_t>(output);
            routed_ |= bit;
        }
    }

    [[nodiscard]] int output(int voice) const noexcept
    {
        if ((routed_ & (1U << voice)) == 0) { return -1; }
        return outputs_[static_cast<std::size_t>(voice)];
    }

    void publish(std::uint16_t high) noexcept
    {
        high &= routed_;
        if (high != high_) { write(high); }
    }

    void widen(int voices) noexcept
    {
        const int channels = std::max(1, voices);
        if (channels != channels_) { setChannels(channels); }
    }

    void rebind() noexcept
    { channels_ = 0; }

    void release() noexcept
    {
        publish(0);
        routed_ = 0;
    }

   private:
    void write(std::uint16_t high) noexcept;
    void setChannels(int channels) noexcept;
    void setLane(int output, int voice, float voltage) noexcept
    {
        members_[static_cast<std::size_t>(output / OutX::OUTPUTS_LEN)]
            ->outputs[OutX::OUTPUTS + output % OutX::OUTPUTS_LEN]
            .setVoltage(voltage, voice);
    }

    const Members& members_;
    std::array<std::uint8_t, 16> outputs_{};
    std::uint16_t routed_ = 0;
    std::uint16_t high_ = 0;
    int channels_ = 0;
};

}  // namespace chain
