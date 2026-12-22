#pragma once

#include <cstddef>
#include <optional>

namespace spike_resize {

inline constexpr int kPageGates = 16;
inline constexpr int kMaxPages = 4;
inline constexpr float kPageWidth = 60.0F;

[[nodiscard]] constexpr int pageCount(int gateCount) noexcept
{
    const bool valid = gateCount >= kPageGates && gateCount <= kPageGates * kMaxPages &&
                       gateCount % kPageGates == 0;
    return valid ? gateCount / kPageGates : 1;
}

[[nodiscard]] constexpr float panelWidth(int gateCount) noexcept
{ return static_cast<float>(pageCount(gateCount)) * kPageWidth; }

[[nodiscard]] constexpr std::size_t countItem(int gateCount) noexcept
{ return static_cast<std::size_t>(pageCount(gateCount) - 1); }

struct CountChange {
    int oldCount = kPageGates;
    int newCount = kPageGates;

    [[nodiscard]] constexpr int applied(bool undo) const noexcept
    { return undo ? oldCount : newCount; }
};

[[nodiscard]] constexpr std::optional<CountChange> pickCount(int currentCount,
                                                             std::size_t index) noexcept
{
    if (index >= static_cast<std::size_t>(kMaxPages)) { return std::nullopt; }
    const int count = (static_cast<int>(index) + 1) * kPageGates;
    if (count == currentCount) { return std::nullopt; }
    return CountChange{currentCount, count};
}

}  // namespace spike_resize
