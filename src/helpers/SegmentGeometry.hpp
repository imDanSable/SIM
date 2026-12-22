#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace helper {

inline constexpr int kSegmentColumnSize = 8;
inline constexpr int kMaxSegmentPositions = 64;

struct SegmentRun {
    std::uint8_t column = 0;
    std::uint8_t first = 0;
    std::uint8_t last = 0;
    bool rangeStart = false;
    bool rangeEnd = false;

    [[nodiscard]] bool operator==(const SegmentRun&) const = default;
};

struct SegmentRuns {
    static constexpr std::size_t kCapacity = 32;

    std::array<SegmentRun, kCapacity> runs{};
    std::size_t count = 0;
};

[[nodiscard]] constexpr std::uint64_t segmentMask(int start, int length, int maximum) noexcept
{
    if (length <= 0) { return 0; }
    const int positions = std::clamp(maximum, 1, kMaxSegmentPositions);
    const int first = start % positions;
    const std::uint64_t all = ~std::uint64_t{0} >> (kMaxSegmentPositions - positions);
    const std::uint64_t low =
        ~std::uint64_t{0} >> (kMaxSegmentPositions - std::min(length, positions));
    if (first == 0) { return low; }
    return ((low << first) | (low >> (positions - first))) & all;
}

[[nodiscard]] constexpr SegmentRuns segmentRuns(std::uint64_t marked, int maximum) noexcept
{
    SegmentRuns geometry{};
    const int positions = std::clamp(maximum, 1, kMaxSegmentPositions);
    const std::uint64_t all = ~std::uint64_t{0} >> (kMaxSegmentPositions - positions);
    marked &= all;
    const bool whole = marked == all;
    const auto has = [marked, positions](int position) {
        return ((marked >> ((position + positions) % positions)) & 1U) != 0;
    };
    for (int position = 0; position < positions;) {
        if (!has(position)) {
            ++position;
            continue;
        }
        const int column = position / kSegmentColumnSize;
        const int columnEnd = std::min(positions, (column + 1) * kSegmentColumnSize) - 1;
        int last = position;
        while (last < columnEnd && has(last + 1)) {
            ++last;
        }
        geometry.runs[geometry.count++] = {
            .column = static_cast<std::uint8_t>(column),
            .first = static_cast<std::uint8_t>(position % kSegmentColumnSize),
            .last = static_cast<std::uint8_t>(last % kSegmentColumnSize),
            .rangeStart = whole ? position == 0 : !has(position - 1),
            .rangeEnd = whole ? last == positions - 1 : !has(last + 1),
        };
        position = last + 1;
    }
    return geometry;
}

}  // namespace helper
