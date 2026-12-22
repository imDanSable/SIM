#include "OutXGates.hpp"

#include <bit>

namespace chain {

void OutXGates::write(std::uint16_t high) noexcept
{
    for (auto changed = static_cast<unsigned>(high ^ high_); changed != 0;
         changed &= changed - 1U) {
        const int voice = std::countr_zero(changed);
        setLane(outputs_[static_cast<std::size_t>(voice)], voice,
                (high & (1U << voice)) != 0 ? 10.0F : 0.0F);
    }
    high_ = high;
}

void OutXGates::setChannels(int channels) noexcept
{
    channels_ = channels;
    high_ &= static_cast<std::uint16_t>((1U << channels) - 1U);
    for (OutX* member : members_) {
        if (member == nullptr) { break; }
        for (unsigned ports = member->connectedOutputMask(); ports != 0; ports &= ports - 1U) {
            member->outputs[OutX::OUTPUTS + std::countr_zero(ports)].setChannels(channels);
        }
    }
}

}  // namespace chain
