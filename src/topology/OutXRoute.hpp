#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace topology {

[[nodiscard]] constexpr int outxBitWidth(unsigned value) noexcept
{ return std::numeric_limits<unsigned>::digits - std::countl_zero(value); }

[[nodiscard]] constexpr std::uint16_t outxCandidates(std::uint16_t patched,
                                                     bool normalled,
                                                     int position) noexcept
{ return static_cast<std::uint16_t>(patched & (normalled ? 0xffffU << position : 1U << position)); }

[[nodiscard]] constexpr std::uint16_t outxRoutedPositions(std::uint16_t patched,
                                                          bool normalled) noexcept
{
    if (!normalled) { return patched; }
    return static_cast<std::uint16_t>((1U << static_cast<unsigned>(outxBitWidth(patched))) - 1U);
}

[[nodiscard]] constexpr int outxFirstPosition(std::uint16_t patched,
                                              int jack,
                                              bool normalled) noexcept
{
    if (!normalled) { return jack; }
    return outxBitWidth(patched & ((1U << static_cast<unsigned>(jack)) - 1U));
}

constexpr int kMaxOutXPages = 4;

struct OutXPage {
    std::uint16_t patched = 0;
    bool normalled = false;
    bool cut = false;
};

template <typename Pages>
[[nodiscard]] constexpr int outxOutput(const Pages& pages, int position) noexcept
{
    const int first = position % 16;
    const auto& page = pages[static_cast<std::size_t>(position / 16)];
    const unsigned candidates = outxCandidates(page.patched, page.normalled, first);
    return candidates != 0 ? position - first + std::countr_zero(candidates) : -1;
}

}  // namespace topology
