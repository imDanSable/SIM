#include "PhiPhasorShared.hpp"  // IWYU pragma: keep

void Phi::phasorSample(float sampleTime, Step& step) noexcept
{
    const auto [sample, gateHigh] = advancePhasor(sampleTime, true, step);
    publishPhasor(sample, gateHigh, sampleTime, step);
}
