#include "GrooverRandomization.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <tuple>
#include <utility>

namespace groover {
namespace {

std::uint32_t mix(std::uint32_t x)
{
    x ^= x >> 16U;
    x *= 0x7feb352dU;
    x ^= x >> 15U;
    x *= 0x846ca68bU;
    return x ^ (x >> 16U);
}

struct Noise {
    std::uint32_t key;

    [[nodiscard]] std::uint32_t bits(int stream, int k) const
    {
        return mix(key ^
                   mix(static_cast<std::uint32_t>(stream) << 16U | static_cast<std::uint32_t>(k)));
    }
    [[nodiscard]] float uniform(int stream, int k) const
    { return static_cast<float>(bits(stream, k) >> 8U) * 0x1p-24F; }
    [[nodiscard]] int below(int stream, int k, int n) const
    {
        return static_cast<int>(std::uint64_t{bits(stream, k)} * static_cast<std::uint64_t>(n) >>
                                32U);
    }
};

void perturb(const Params& p, Scratch& s, int pass)
{
    const Tree& tree = s.tree;
    const int n = tree.leafCount;
    const float amount = p.randomRank * static_cast<float>(n);
    const Noise noise{mix(p.rankSeed ^ mix(static_cast<std::uint32_t>(pass) + 1U))};
    auto& shuffled = s.order;
    auto& positions = s.eligible;
    std::iota(shuffled.begin(), shuffled.begin() + n, std::uint16_t{0});
    const auto sortBy = [&](auto key) {
        for (int r = 0; r < n; ++r) {
            s.key[r] = key(r);
        }
        std::sort(shuffled.begin(), shuffled.begin() + n,
                  [&s](int a, int b) { return std::tie(s.key[a], a) < std::tie(s.key[b], b); });
    };
    const auto shuffle = [&](int stream, int count) {
        for (int k = count - 1; k > 0; --k) {
            std::swap(shuffled[positions[k]], shuffled[positions[noise.below(stream, k, k + 1)]]);
        }
    };
    switch (p.rankOperator) {
        case RankOperator::Uniform:
            sortBy([&](int r) {
                return static_cast<float>(r) + amount * (noise.uniform(0, r) - 0.5F);
            });
            break;
        case RankOperator::Gaussian:
            sortBy([&, spare = 0.0F](int r) mutable {
                if (r % 2 == 1) { return static_cast<float>(r) + spare; }
                const float radius =
                    amount * 0.5F * std::sqrt(-2.0F * std::log(1.0F - noise.uniform(0, r)));
                const float angle = 2.0F * std::numbers::pi_v<float> * noise.uniform(1, r);
                spare = radius * std::sin(angle);
                return static_cast<float>(r) + radius * std::cos(angle);
            });
            break;
        case RankOperator::Window: {
            const int block = static_cast<int>(std::lround(amount)) + 1;
            for (int first = -noise.below(0, 0, block), b = 1; first < n; first += block, ++b) {
                int count = 0;
                for (int r = std::max(first, 0); r < std::min(first + block, n); ++r) {
                    positions[count++] = static_cast<std::uint16_t>(r);
                }
                shuffle(b, count);
            }
            break;
        }
        case RankOperator::PartialShuffle: {
            int count = 0;
            for (int r = 0; r < n; ++r) {
                if (noise.uniform(0, r) < p.randomRank) {
                    positions[count++] = static_cast<std::uint16_t>(r);
                }
            }
            shuffle(1, count);
            break;
        }
        case RankOperator::NeighbourSwaps:
            for (int k = 0, swaps = static_cast<int>(std::lround(amount)); n > 1 && k < swaps;
                 ++k) {
                const int r = noise.below(0, k, n - 1);
                std::swap(shuffled[r], shuffled[r + 1]);
            }
            break;
        case RankOperator::StratumShuffle: {
            const auto& height = s.ranker.height;
            const int leafLevel = height[0];
            s.stratum[0] = 0;
            for (int node = 0; node < tree.nodeCount; ++node) {
                const Node& parent = tree.nodes[node];
                for (int c = 0; c < parent.childCount; ++c) {
                    const int child = parent.firstChild + c;
                    s.stratum[child] = static_cast<std::uint8_t>(
                        c == 0 ? s.stratum[node] : leafLevel + 1 - height[node]);
                }
            }
            const int firstLeaf = tree.nodeCount - n;
            for (int level = 0; level <= leafLevel; ++level) {
                if (noise.uniform(0, level) >= p.randomRank) { continue; }
                int count = 0;
                for (int t = 0; t < n; ++t) {
                    if (s.stratum[firstLeaf + t] == level) { positions[count++] = s.rank[t]; }
                }
                shuffle(1 + level, count);
            }
            break;
        }
    }
    for (int i = 0; i < n; ++i) {
        positions[shuffled[i]] = static_cast<std::uint16_t>(i);
    }
    for (int t = 0; t < n; ++t) {
        s.noisyRank[t] = positions[s.rank[t]];
    }
}

constexpr std::array<RankStages, 3> kPassStages{RankStages{0b00001}, RankStages{0b00100},
                                                RankStages{0b11000}};

bool reaches(const Params& p, RankStages stages)
{ return p.randomRank > 0.0F && (p.rankStages & stages).any(); }

}  // namespace

const Ranks& rankFor(const Params& p, const Scratch& s, RankStage stage)
{ return reaches(p, RankStages{1ULL << static_cast<unsigned>(stage)}) ? s.noisyRank : s.rank; }

void addRankNoise(const Params& p, Scratch& s, int pass)
{
    RankStages stages = kPassStages[static_cast<std::size_t>(pass)];
    stages[static_cast<std::size_t>(RankStage::Density)] =
        pass == static_cast<int>(p.thinningPosition);
    if (reaches(p, stages)) { perturb(p, s, pass); }
}

}  // namespace groover
