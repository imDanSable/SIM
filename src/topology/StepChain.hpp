#pragma once

#include "ReXWindow.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

namespace topology {

constexpr int kMaxReX = 2;
constexpr int kMaxOperations = 3;
constexpr int kMaxInXPorts = 16;

enum class OperationKind : std::uint8_t { ReX, InX };

enum class InXMode : std::uint8_t { Overwrite, Insert, Combine };

struct OperationSpec {
    OperationKind kind = OperationKind::ReX;
    std::uint8_t rexIndex = 0;
};

struct InXLanes {
    InXMode mode = InXMode::Overwrite;
    std::array<int, kMaxInXPorts> widths{};

    [[nodiscard]] constexpr int inserted() const noexcept
    {
        if (mode != InXMode::Insert) { return 0; }
        int lanes = 0;
        for (const int width : widths) {
            lanes += width;
        }
        return lanes;
    }

    friend constexpr bool operator==(const InXLanes&, const InXLanes&) = default;
};

struct StepRoute {
    int step = 0;
    int port = -1;
    int lane = -1;
    bool combine = false;

    friend constexpr bool operator==(const StepRoute&, const StepRoute&) = default;
};

struct StepChain {
    struct Stage {
        OperationKind kind = OperationKind::ReX;
        std::uint8_t start = 0;
        std::uint8_t inputLength = 1;
    };

    std::array<Stage, kMaxOperations> stages{};
    std::uint8_t count = 0;
    std::uint8_t length = 1;

    [[nodiscard]] constexpr StepRoute route(int position, const InXLanes& lanes) const noexcept
    {
        StepRoute result;
        int at = length > 0 ? ((position % length) + length) % length : -1;
        for (int index = count - 1; index >= 0 && at >= 0; --index) {
            const Stage& stage = stages[static_cast<std::size_t>(index)];
            if (stage.kind == OperationKind::ReX) { at = (stage.start + at) % stage.inputLength; }
            else if (lanes.mode == InXMode::Insert) {
                at = insertedAt(at, stage.inputLength, lanes, result);
            }
            else if (const int port = at % kMaxInXPorts;
                     lanes.widths[static_cast<std::size_t>(port)] > 0) {
                result.port = port;
                result.combine = lanes.mode == InXMode::Combine;
            }
        }
        result.step = at;
        return result;
    }

    [[nodiscard]] constexpr std::uint64_t played(const InXLanes& lanes) const noexcept
    {
        std::uint64_t steps = 0;
        for (int position = 0; position < length; ++position) {
            const StepRoute at = route(position, lanes);
            if (at.lane < 0) { steps |= std::uint64_t{1} << at.step; }
        }
        return steps;
    }

   private:
    [[nodiscard]] static constexpr int insertedAt(int at,
                                                  int inputLength,
                                                  const InXLanes& lanes,
                                                  StepRoute& route) noexcept
    {
        for (int port = 0; port < kMaxInXPorts; ++port) {
            const int width = lanes.widths[static_cast<std::size_t>(port)];
            if (at < width) {
                route.port = port;
                route.lane = at;
                return std::min(port, inputLength - 1);
            }
            at -= width;
            if (port >= inputLength) { continue; }
            if (at == 0) { return port; }
            --at;
        }
        return std::min(kMaxInXPorts + at, inputLength - 1);
    }
};

[[nodiscard]] constexpr StepChain stepChain(int base,
                                            int domain,
                                            std::span<const OperationSpec> operations,
                                            std::span<const ReXWindow> rex,
                                            int inserted) noexcept
{
    const int n = std::clamp(domain, 1, 255);
    StepChain chain;
    int length = std::clamp(base, 0, n);
    for (const OperationSpec& operation : operations) {
        auto& stage = chain.stages[chain.count++];
        stage.kind = operation.kind;
        stage.inputLength = static_cast<std::uint8_t>(length);
        if (operation.kind == OperationKind::ReX) {
            if (length == 0) { continue; }
            const ReXWindow& window = rex[operation.rexIndex];
            stage.start = static_cast<std::uint8_t>(((window.start % length) + length) % length);
            length = std::clamp(window.width, 1, n);
        }
        else {
            length = std::min(n, length + inserted);
        }
    }
    chain.length = static_cast<std::uint8_t>(length);
    return chain;
}

[[nodiscard]] constexpr StepChain stepChain(int domain,
                                            std::span<const OperationSpec> operations,
                                            std::span<const ReXWindow> rex,
                                            int inserted) noexcept
{
    const int n = std::max(domain, 1);
    return stepChain(n, n, operations, rex, inserted);
}

}  // namespace topology
