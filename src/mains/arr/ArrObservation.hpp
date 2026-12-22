#pragma once

#include "../../chain/SequenceObservation.hpp"

#include <array>
#include <cstdint>

class ArrObservation final : public SequenceObservation {
   public:
    ArrObservation(Connectable& main, int knobParam, int familyParam, int mainOutput) noexcept;

    void acquireKnobs(std::array<float, 16>& knobs) noexcept;
    [[nodiscard]] int acquireFamily() noexcept;
    void acquireSources(topology::RuntimeValues& values,
                        std::uint16_t ports,
                        const topology::LayoutFacts& facts) noexcept;

   private:
    int knobParam_;
    int familyParam_;
};
