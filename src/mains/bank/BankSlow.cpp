#include "Bank.hpp"

#include <array>

void Bank::adoptStructure() noexcept
{
    observation_.adoptStructure();
    observation_.forgetInXGates();
    follow(true);
}

bool Bank::readControls() noexcept
{
    const std::uint16_t latches = controls_.latches;
    controls_ = observation_.acquireControls();
    return controls_.latches != latches;
}

void Bank::publish(std::uint16_t gates, int length) noexcept
{
    std::array<float, 16> sequence;
    for (unsigned position = 0; position < sequence.size(); ++position) {
        sequence[position] = ((gates >> position) & 1U) != 0 ? controls_.high : controls_.low;
    }
    if (!observation_.holds(sequence, length)) { observation_.publish(sequence, length); }
}
