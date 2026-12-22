#pragma once

#include "Composition.hpp"

#include <array>
#include <cstdint>
#include <span>

struct SequenceLayout {
    bool adopt(std::span<const topology::OperationSpec> operations,
               const topology::LayoutFacts& read) noexcept
    {
        if (valid_ && read == facts) { return false; }
        compose(operations, read);
        return true;
    }
    void invalidate() noexcept
    { valid_ = false; }

    topology::LayoutFacts facts{.rex = {{{0, 16}, {0, 16}}}};
    topology::StepChain steps{};
    std::array<topology::ValueRecipe, 16> recipes{};
    std::uint16_t played = 0xffffU;
    std::uint16_t inXPorts = 0;

   private:
    void compose(std::span<const topology::OperationSpec> operations,
                 const topology::LayoutFacts& read) noexcept;

    bool valid_ = false;
};
