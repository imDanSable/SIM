#include "Vary.hpp"

#include "../../helpers/ControlRate.hpp"

void Vary::process(const ProcessArgs&)
{
    if (controlTick(controlCounter_)) [[unlikely]] { return control(); }
    sample();
}

void Vary::sample() noexcept
{
    const bool dead = watching_ && watch();
    const auto run = [&](int width, auto ticked) {
        if (width <= 1) [[likely]] {
            if (ticked(0)) [[unlikely]] { step(kEvery); }
            return;
        }
        std::uint32_t due = 0;
        for (int c = 0; c < channels_; ++c) {
            due |= static_cast<std::uint32_t>(ticked(c)) << c;
        }
        if (due != 0) [[unlikely]] { step(due); }
    };
    const Cv trigger = jack(INPUT_TRIGGER);
    if (trigger.width > 0) [[likely]] {
        run(trigger.width,
            [&](int lane) { return tickedByTrig(lane, trigger.volts[lane]) && !dead; });
    }
    else if (tickedByTempo()) [[unlikely]] {
        step(kEvery);
    }
    if (depth_ > 0) [[unlikely]] { glide(); }
}
