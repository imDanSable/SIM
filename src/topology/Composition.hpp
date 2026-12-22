#pragma once

#include "StepChain.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace topology {

struct LayoutFacts {
    int baseLength = 0;
    std::array<ReXWindow, kMaxReX> rex{};
    InXLanes inX{};

    friend constexpr bool operator==(const LayoutFacts&, const LayoutFacts&) = default;
};

enum class SourceKind : std::uint8_t { Zero, Base, Port };

struct SourceAddress {
    SourceKind kind = SourceKind::Zero;
    int index = 0;
    int channel = 0;
    int width = 0;
};

struct ValueRecipe {
    SourceAddress primary;
    SourceAddress secondary;
    bool combine = false;
    std::int8_t baseStep = -1;
};

struct RuntimeValues {
    std::span<const float> base;
    std::array<std::span<const float>, kMaxInXPorts> inX{};
};

struct ResolvedValue {
    float value = 0.0F;
    std::int8_t baseStep = -1;
};

[[nodiscard]] ValueRecipe recipe(const StepRoute& route, const InXLanes& lanes) noexcept;
[[nodiscard]] ResolvedValue evaluateVoltage(const ValueRecipe& recipe,
                                            int voice,
                                            const RuntimeValues& values) noexcept;

}  // namespace topology
