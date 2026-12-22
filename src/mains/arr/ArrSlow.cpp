#include "Arr.hpp"

#include <array>
#include <span>

void Arr::adoptStructure() noexcept
{
    observation_.adoptStructure();
    follow(true);
}

void Arr::readControls() noexcept
{
    const int family = observation_.acquireFamily();
    const std::uint32_t word = quantizerWord_;
    if (family != processFamily_ || word != processWord_) {
        processFamily_ = family;
        processWord_ = word;
        processQuantizer_.configure(
            makeQuantizeSettings(family, arr::unpackQuantizerControls(word)));
        observation_.invalidatePublication();
    }
    observation_.acquireKnobs(knobCache_);
}

void Arr::publish(std::span<const float, 16> values, int length) noexcept
{
    const auto count = static_cast<std::size_t>(length);
    std::array<float, 16> sequence{};
    processQuantizer_.quantize(values.first(count), std::span<float>(sequence).first(count));
    observation_.publish(sequence, length);
}
