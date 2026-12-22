#pragma once

#include <algorithm>

namespace topology {

struct ReXControls {
    float start = 0.0F;
    float length = 0.0F;

    friend constexpr bool operator==(const ReXControls&, const ReXControls&) = default;
};

struct ReXWindow {
    int start = 0;
    int width = 0;

    friend constexpr bool operator==(const ReXWindow&, const ReXWindow&) = default;
};

[[nodiscard]] constexpr float cvControl(float volts) noexcept
{ return volts * 0.1F; }

[[nodiscard]] inline int rexGate(int domain, float position, int lowest, int nudge) noexcept
{
    const int n = std::max(domain, 1);
    int gate =
        std::min(static_cast<int>(std::clamp(position, 0.0F, 1.0F) * static_cast<float>(n)), n - 1);
    if (nudge != 0) {
        gate = (gate + nudge) % n;
        if (gate < 0) { gate += n; }
    }
    return gate + lowest;
}

[[nodiscard]] constexpr float rexPosition(int domain, float gate, int lowest) noexcept
{
    constexpr float kInside = 0.125F;
    return (gate + (lowest == 0 ? kInside : -kInside)) / static_cast<float>(domain);
}

[[nodiscard]] inline ReXWindow rexWindow(int domain,
                                         float start,
                                         float length,
                                         int startNudge,
                                         int lengthNudge) noexcept
{ return {rexGate(domain, start, 0, startNudge), rexGate(domain, length, 1, lengthNudge)}; }

}  // namespace topology
