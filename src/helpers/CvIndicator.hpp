#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <optional>

namespace helper {

[[nodiscard]] inline float addCv(float value, float volts, float low, float high) noexcept
{ return std::clamp(value + volts / 10.0F * (high - low), low, high); }

using CvSource = std::function<std::optional<float>(int paramId, float value)>;

struct CvArc {
    float from;
    float to;
    bool clockwise;
    bool clamped;
};

[[nodiscard]] inline std::optional<CvArc> cvArc(float value,
                                                float end,
                                                float low,
                                                float high,
                                                float minAngle,
                                                float maxAngle,
                                                bool wraps = false) noexcept
{
    const auto angle = [=](float v) {
        return minAngle + (v - low) / (high - low) * (maxAngle - minAngle) -
               0.5F * std::numbers::pi_v<float>;
    };
    const float from = angle(value);
    const float to = angle(end);
    if (std::abs(to - from) < 1e-3F) { return std::nullopt; }
    return CvArc{from, to, to > from, !wraps && (end <= low || end >= high)};
}

struct CvCount {
    float count;
    bool clamped;
};

[[nodiscard]] inline std::optional<CvCount> cvCount(float value,
                                                    float end,
                                                    float low,
                                                    float high) noexcept
{
    const float count = std::round(end);
    if (count == value) { return std::nullopt; }
    return CvCount{count, count <= low || count >= high};
}

[[nodiscard]] inline std::optional<CvCount> cvCount(const CvSource& cvSource,
                                                    int paramId,
                                                    float value,
                                                    float low,
                                                    float high)
{
    const std::optional<float> end = cvSource ? cvSource(paramId, value) : std::nullopt;
    return end ? cvCount(std::round(value), *end, low, high) : std::nullopt;
}

}  // namespace helper
