#pragma once

#include "GrooverBrain.hpp"

namespace groover {

using Ranks = std::array<std::uint16_t, kMaxSlots>;

void addRankNoise(const Params& p, Scratch& s, int pass);

[[nodiscard]] const Ranks& rankFor(const Params& p, const Scratch& s, RankStage stage);

}  // namespace groover
