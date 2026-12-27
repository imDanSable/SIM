#pragma once

#include "GrooverGrouping.hpp"
#include "GrooverLoop.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>

namespace groover {

inline constexpr int kMaxSlots = 512;
inline constexpr int kMaxNodes = 3 * kMaxSlots;
inline constexpr int kMaxPatternBeats = 4 * 16;
static_assert(1 + 4 * kMaxBarNodes + 2 * kMaxSlots <= kMaxNodes);

[[nodiscard]] inline float gateShare(float share)
{ return std::clamp(share, 0.01F, 0.99F); }

enum class TupletSlots : std::uint8_t { Excluded, Included, Preferred };

enum class ThinningPosition : std::uint8_t { BeforeTuplets, AfterTuplets, AfterRatchets };

enum class VariationRange : std::uint8_t { AllSlots, PlayingSlots };

enum class RankOperator : std::uint8_t {
    Uniform,
    Gaussian,
    Window,
    PartialShuffle,
    NeighbourSwaps,
    StratumShuffle,
};
enum class RankStage : std::uint8_t { Tuplet, Density, Ratchet, Velocity, Duration };
using RankStages = std::bitset<5>;

enum class GroupingMode : std::uint8_t { Barlow, Scamp };

enum class SwingMode : std::int8_t { Beat = -1, HalfBeat, QuarterBeat, First, Inside, Rank };

struct Params {
    int beats = 4;
    int bars = 1;
    int rate = 1;
    ScampBar grouping{};
    GroupingMode groupingMode = GroupingMode::Barlow;
    int tupletCount = 3;
    int ratchetCount = 2;
    bool ratchetHighest = false;
    TupletSlots tupletSlots = TupletSlots::Excluded;
    float tupletDensity = 0.0F;
    float ratchetDensity = 0.0F;
    float density = 1.0F;
    float ceiling = 1.0F;
    float densityRotation = 0.0F;
    ThinningPosition thinningPosition = ThinningPosition::AfterRatchets;
    float tupletRotation = 0.0F;
    float ratchetRotation = 0.0F;
    float velocityRotation = 0.0F;
    float baseVelocity = 10.0F;
    float velocityDepth = 0.4F;
    VariationRange variationRange = VariationRange::AllSlots;
    float duration = 0.8F;
    float durationSpread = 0.4F;
    SwingMode swingMode = SwingMode::HalfBeat;
    float swing = 0.0F;
    std::bitset<kMaxPatternBeats> splitPairs{};
    float skip = 0.0F;
    float randomRank = 0.0F;
    RankOperator rankOperator = RankOperator::Gaussian;
    RankStages rankStages{};
    std::uint32_t rankSeed = 0;

    void fitBeatPairs(const Loop& loop, int elapsed, bool playSync, bool measured) noexcept;
    void finishPair(const Params& playing, const Loop& loop, int step) noexcept;
    [[nodiscard]] bool swingsBeat(int beat) const noexcept
    {
        return swingMode == SwingMode::Beat && beat % beats % 2 == 1 &&
               !splitPairs[static_cast<std::size_t>(beat)];
    }

    [[nodiscard]] bool scampSelected() const noexcept
    { return groupingMode == GroupingMode::Scamp; }

    [[nodiscard]] bool playsScamp() const noexcept
    { return grouping.pulses() > 0; }

    void fitGrouping(const ScampBar& entered)
    { grouping = scampSelected() && entered.pulses() == beats * rate ? entered : ScampBar{}; }

    bool operator==(const Params&) const = default;
};

struct Pattern {
    int count = 0;
    std::array<float, kMaxSlots> start;
    std::array<float, kMaxSlots> end;
    std::array<float, kMaxSlots> velocity;
    std::array<float, kMaxSlots> duration;
    std::array<float, kMaxSlots> playProbability;
    std::bitset<kMaxSlots> on;
};

struct Node {
    std::uint16_t firstChild;
    std::uint8_t childCount;
};

enum class Role : std::uint8_t { Bar, Group, Pulse, Hit };

struct Tree {
    std::array<Node, kMaxNodes> nodes;
    std::array<double, kMaxNodes> span;
    std::array<std::uint16_t, kMaxNodes> timeOf;
    std::array<Role, kMaxNodes> role;
    std::array<std::uint16_t, kMaxSlots> pulseGroups;
    int pulseGroupCount = 0;
    int nodeCount = 0;
    int leafCount = 0;

    void clear()
    {
        nodes[0] = Node{};
        span[0] = 1.0;
        role[0] = Role::Bar;
        pulseGroupCount = 0;
        nodeCount = 1;
        leafCount = 0;
    }

    [[nodiscard]] int hitOf(int slot) const
    { return nodeCount - leafCount + slot; }

    template <typename Fn>
    void forEachStraightStart(Fn fn) const
    {
        const int first = hitOf(0);
        double at = 0.0;
        for (int slot = 0; slot < leafCount; ++slot) {
            const double width = span[first + slot];
            fn(slot, at, width);
            at += width;
        }
    }

    void scampBar(int node, const ScampBar& bar);

    void give(int node, int count, Role childRole)
    {
        nodes[node] = Node{static_cast<std::uint16_t>(nodeCount), static_cast<std::uint8_t>(count)};
        for (int c = 0; c < count; ++c) {
            nodes[nodeCount] = Node{};
            role[nodeCount] = childRole;
            span[nodeCount++] = span[node] / count;
        }
    }
};

struct RankItem {
    std::uint16_t node;
    std::uint8_t pad;
    bool leaf;
};

struct RankScratch {
    std::array<std::uint8_t, kMaxNodes> height;
    std::array<RankItem, kMaxSlots> current;
    std::array<RankItem, kMaxSlots> next;
    std::array<RankItem, kMaxSlots> elements;
    std::array<std::uint16_t, kMaxSlots> groupStart;
    std::array<std::uint16_t, kMaxSlots> groupEnd;
};

void rankLeaves(const Tree& tree, RankScratch& scratch, std::array<std::uint16_t, kMaxSlots>& out);

struct Scratch {
    Tree tree;
    RankScratch ranker;
    std::array<std::uint16_t, kMaxSlots> rank;
    std::array<std::uint16_t, kMaxSlots> noisyRank;
    std::array<float, kMaxSlots> key;
    std::array<std::uint8_t, kMaxNodes> stratum;
    std::array<std::uint16_t, kMaxSlots> order;
    std::array<std::uint16_t, kMaxSlots> eligible;
    std::array<std::uint8_t, kMaxSlots> pulseGroupSize;
    std::array<std::uint8_t, kMaxSlots> ratchet;
    std::bitset<kMaxSlots> selected;
    int densityListCount = 0;
    int densitySelectedCount = 0;
    int densityOffset = 0;
    std::bitset<kMaxSlots> inTuplet;
    std::array<float, kMaxSlots> velocityShare;
    std::array<float, kMaxSlots> durationShare;
};

void compose(const Params& params, Scratch& scratch, Pattern& out);

struct Arc {
    float from;
    float to;
};

struct Marks {
    std::array<float, kMaxSlots> rank;
    std::array<Arc, kMaxSlots> pulseGroups;
    std::array<Arc, kMaxSlots> tuplets;
    std::array<Arc, kMaxSlots> ratchets;
    int slotCount = 0;
    int densityListCount = 0;
    int densitySelectedCount = 0;
    int densityOffset = 0;
    int ratchetCandidateCount = 0;
    int pulseGroupCount = 0;
    int tupletCount = 0;
    int ratchetCount = 0;
};

void mark(const Scratch& scratch, const Pattern& pattern, Marks& out);

[[nodiscard]] int skipAllowance(const Pattern& pattern, Loop::Bounds bounds) noexcept;

}  // namespace groover
