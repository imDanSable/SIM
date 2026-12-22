#include "BankObservation.hpp"

#include "../../helpers/VoltageSpan.hpp"

#include <bit>

BankObservation::BankObservation(Connectable& main,
                                 int gateParam,
                                 int magnitudeParam,
                                 int bipolarParam,
                                 int gateLight,
                                 int mainOutput) noexcept
    : SequenceObservation(main, mainOutput),
      gateParam_(gateParam),
      magnitudeParam_(magnitudeParam),
      bipolarParam_(bipolarParam),
      gateLight_(gateLight)
{
}

BankObservation::Controls BankObservation::acquireControls() noexcept
{
    Controls controls;
    for (int gate = 0; gate < 16; ++gate) {
        if (main_.params[gateParam_ + gate].getValue() > 0.5F) {
            controls.latches |= static_cast<std::uint16_t>(1U << static_cast<unsigned>(gate));
        }
    }
    const auto [low, high] =
        voltage::bounds(static_cast<voltage::Magnitude>(main_.params[magnitudeParam_].getValue()),
                        main_.params[bipolarParam_].getValue() > 0.5F);
    controls.low = low;
    controls.high = high;
    return controls;
}

void BankObservation::acquireInXGates(std::uint16_t ports, const topology::InXLanes& lanes) noexcept
{
    for (unsigned rest = ports; rest != 0; rest &= rest - 1U) {
        const int port = std::countr_zero(rest);
        const auto index = static_cast<std::size_t>(port);
        const int channels = lanes.mode == topology::InXMode::Insert ? lanes.widths[index] : 1;
        for (int channel = 0; channel < channels; ++channel) {
            inXGates_[index][static_cast<std::size_t>(channel)].process(
                EndpointObservation::inXVoltage(*members(), port, channel), helper::kSchmittLow,
                helper::kSchmittHigh);
        }
    }
}

void BankObservation::publishLights(std::uint16_t latches, std::uint16_t played) noexcept
{
    for (int gate = 0; gate < 16; ++gate) {
        const float brightness =
            ((latches >> gate) & 1U) == 0 ? 0.0F : (((played >> gate) & 1U) != 0 ? 1.0F : 0.2F);
        main_.lights[gateLight_ + gate].setBrightness(brightness);
    }
}
