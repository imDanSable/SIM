#pragma once

#include <algorithm>
#include <cmath>

namespace groover {

inline constexpr float kOnBeat = 1e-5F;

[[nodiscard]] inline float beforeBeat(int beat, int patternBeats) noexcept
{ return (static_cast<float>(beat) - kOnBeat) / static_cast<float>(patternBeats); }

struct Loop {
    int patternLength = 0;
    int first = 0;
    int length = 0;

    Loop() = default;
    Loop(int patternLength, int first, int length) noexcept
        : patternLength(patternLength),
          first(std::min(first, patternLength - 1)),
          length(std::clamp(length, 1, patternLength))
    {
    }

    [[nodiscard]] static Loop published(int patternLength, int first, int length) noexcept
    {
        return patternLength > 0 ? Loop(patternLength, length > 0 ? std::max(first, 0) : 0,
                                        length > 0 ? length : patternLength)
                                 : Loop();
    }

    [[nodiscard]] static Loop fit(int patternLength, float start, float length) noexcept
    {
        const auto beats = [patternLength](float share) {
            return static_cast<int>(std::lround(share * static_cast<float>(patternLength)));
        };
        return {patternLength, beats(start), beats(length)};
    }

    [[nodiscard]] int beat(int beats, bool playSync) const noexcept
    { return (playSync ? beats % patternLength : beats) % length; }

    [[nodiscard]] int at(int step) const noexcept
    { return (first + step) % patternLength; }

    [[nodiscard]] float startShare() const noexcept
    {
        return patternLength > 0 ? static_cast<float>(first) / static_cast<float>(patternLength)
                                 : 0.0F;
    }
    [[nodiscard]] float lengthShare() const noexcept
    {
        return patternLength > 0 ? static_cast<float>(length) / static_cast<float>(patternLength)
                                 : 1.0F;
    }

    struct Bounds {
        float from;
        float to;

        [[nodiscard]] bool contains(float start) const noexcept
        { return (start >= from && start < to) || start + 1.0F < to; }
    };

    [[nodiscard]] Bounds bounds() const noexcept
    {
        return patternLength > 0 ? Bounds{beforeBeat(first, patternLength),
                                          beforeBeat(first + length, patternLength)}
                                 : Bounds{0.0F, 1.0F};
    }

    [[nodiscard]] Loop ticks(int patternTicks) const noexcept
    {
        if (patternLength <= 0) { return {patternTicks, 0, patternTicks}; }
        const auto scaled = [this, patternTicks](int beats) {
            return (beats * patternTicks + patternLength / 2) / patternLength;
        };
        return {patternTicks, scaled(first), scaled(length)};
    }

    bool operator==(const Loop&) const = default;
};

}  // namespace groover
