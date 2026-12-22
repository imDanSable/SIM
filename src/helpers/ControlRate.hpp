#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "../plugin.hpp"

inline constexpr std::array<unsigned, 4> kControlPeriods{16, 64, 256, 1024};
inline constexpr unsigned kDefaultControlPeriod = 64;
inline std::atomic<unsigned> controlMask{kDefaultControlPeriod - 1};

[[nodiscard]] inline unsigned controlPeriod() noexcept
{ return controlMask.load(std::memory_order_relaxed) + 1; }

[[nodiscard]] inline bool controlTick(std::uint32_t& counter) noexcept
{
    const unsigned mask = controlMask.load(std::memory_order_relaxed);
    return (counter++ & mask) == mask;
}

inline void setControlPeriod(unsigned period) noexcept
{
    const bool known =
        std::find(kControlPeriods.begin(), kControlPeriods.end(), period) != kControlPeriods.end();
    controlMask.store((known ? period : kDefaultControlPeriod) - 1, std::memory_order_relaxed);
}

inline void appendControlRateMenu(rack::ui::Menu* menu)
{
    menu->addChild(rack::createIndexSubmenuItem(
        "Control rate",
        std::vector<std::string>{"Fast ÷16", "Normal ÷64", "Eco ÷256", "Very eco ÷1024"},
        [] {
            return static_cast<std::size_t>(
                std::find(kControlPeriods.begin(), kControlPeriods.end(), controlPeriod()) -
                kControlPeriods.begin());
        },
        [](std::size_t index) { setControlPeriod(kControlPeriods.at(index)); }));
}
