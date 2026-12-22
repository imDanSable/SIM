#pragma once

#include <algorithm>
#include <cmath>

namespace phasor {

inline constexpr float kLastPhase = 0x1.fffffep-1F;

struct Position {
    int step = 0;
    float fraction = 0.0F;
};

[[nodiscard]] inline float cycles(float voltage, bool connectEnds) noexcept
{
    const float unbounded = voltage * 0.1F;
    return connectEnds ? std::clamp(unbounded, 0.0F, kLastPhase) : unbounded;
}

[[nodiscard]] inline Position position(float cycles, int length) noexcept
{
    const float scaled = (cycles - std::floor(cycles)) * static_cast<float>(length);
    const int step = std::min(static_cast<int>(scaled), std::max(length - 1, 0));
    return {step, scaled - static_cast<float>(step)};
}

struct Voice {
    int offset = 0;
    float rebase = 0.0F;
    bool reverse = false;
    float progress = 0.0F;
    float cycle = -1.0F;

    [[nodiscard]] Position locate(float driver, int length, bool connectEnds) const noexcept
    {
        auto located = position(cycles(driver, connectEnds) + rebase, length);
        located.step += offset;
        if (located.step >= length) { located.step -= length; }
        return located;
    }

    void follow(float fraction) noexcept
    { progress = reverse ? 1.0F - fraction : fraction; }

    void place(const Position& placed, bool stepped) noexcept
    {
        if (stepped) { reverse = placed.fraction >= 0.5F; }
        follow(placed.fraction);
        cycle = static_cast<float>(placed.step) + placed.fraction;
    }

    void fit(int length) noexcept
    { offset = length > 0 ? offset % length : 0; }

    void restart() noexcept
    {
        offset = 0;
        reverse = false;
        rebase = 0.0F;
    }

    void rebaseAt(float driver, bool connectEnds) noexcept
    { rebase = -cycles(driver, connectEnds); }

    bool shift(float next, int length, bool connectEnds) noexcept
    {
        const float sampled = std::clamp(next, 0.0F, 10.0F);
        const int delta = connectEnds && sampled >= 10.0F
                              ? length - 1
                              : static_cast<int>(sampled * 0.1F * static_cast<float>(length));
        offset = (offset + delta) % length;
        return delta % length != 0;
    }

    bool wrapped(const Position& located, int length, bool shifted) noexcept
    {
        const float now = static_cast<float>(located.step) + located.fraction;
        if (cycle < 0.0F) {
            cycle = now;
            return false;
        }
        const float moved = now - cycle;
        const float half = 0.5F * static_cast<float>(length);
        cycle = now;
        return shifted ? moved < 0.0F : moved < -half || moved > half;
    }

    struct Advance {
        bool wrapped = false;
        bool enters = false;
    };
    [[nodiscard]] Advance advance(const Position& located,
                                  int length,
                                  int playhead,
                                  bool shifted,
                                  bool eoc,
                                  bool wrapEnters) noexcept
    {
        const bool oneStep = wrapEnters && length == 1;
        const bool wrap = (eoc || oneStep) && wrapped(located, length, shifted);
        const bool enters = located.step != playhead || (oneStep && wrap);
        if (!enters) { follow(located.fraction); }
        return {eoc && wrap, enters};
    }
};

}  // namespace phasor
