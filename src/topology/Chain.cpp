#include "Chain.hpp"

#include <algorithm>
#include <array>
#include <deque>
#include <string>

#include "MainModuleRules.hpp"

namespace {
using Rules = std::span<const ExpanderRule>;

constexpr std::array kPhiLeft{
    ExpanderRule{NodeIdentity::ReX, 2},
    ExpanderRule{NodeIdentity::InX, 1},
    ExpanderRule{NodeIdentity::ModX, 1},
};
constexpr std::array kPhiRight{
    ExpanderRule{NodeIdentity::OutX, 4},
    ExpanderRule{NodeIdentity::GaitX, 1},
};
constexpr std::array kArrLeft{
    ExpanderRule{NodeIdentity::ReX, 2},
    ExpanderRule{NodeIdentity::InX, 1},
};
constexpr std::array kArrRight{
    ExpanderRule{NodeIdentity::OutX, 1},
};
constexpr std::array kBankLeft{
    ExpanderRule{NodeIdentity::ReX, 2},
    ExpanderRule{NodeIdentity::InX, 1},
};
constexpr std::array kBankRight{
    ExpanderRule{NodeIdentity::OutX, 1},
};
constexpr std::array kSpikeLeft{
    ExpanderRule{NodeIdentity::ReX, 2},
    ExpanderRule{NodeIdentity::InX, 1},
    ExpanderRule{NodeIdentity::ModX, 1},
};
constexpr std::array kSpikeRight{
    ExpanderRule{NodeIdentity::OutX, 4},
    ExpanderRule{NodeIdentity::GaitX, 1},
};
constexpr std::array kViaLeft{
    ExpanderRule{NodeIdentity::ReX, 2},
    ExpanderRule{NodeIdentity::InX, 1},
};
constexpr std::array kViaRight{
    ExpanderRule{NodeIdentity::OutX, 1},
};
constexpr std::array kGrooverLeft{
    ExpanderRule{NodeIdentity::SubX, 1},
    ExpanderRule{NodeIdentity::GrooverChoke, 1},
};

constexpr std::array kSatelliteRules{
    SatelliteRule{NodeIdentity::MftBank, NodeIdentity::Mft, SatelliteRule::kShared},
    SatelliteRule{NodeIdentity::MftPoly, NodeIdentity::Mft, SatelliteRule::kShared},
    SatelliteRule{NodeIdentity::GrooverChannel, NodeIdentity::Groover, 16},
};
static_assert(std::all_of(kSatelliteRules.begin(),
                          kSatelliteRules.end(),
                          [](const SatelliteRule& rule) { return rule.seats <= 64; }));

const ExpanderRule* findRule(Rules rules, NodeIdentity identity)
{
    for (std::size_t index = 0; index < rules.size(); ++index) {
        if (rules[index].identity == identity) { return &rules[index]; }
    }
    return nullptr;
}

struct Range {
    std::size_t begin = 0;
    std::size_t end = 0;
};
}  // namespace

std::span<const ExpanderRule> chainRules(NodeIdentity mainModule, ChainSide side)
{
    switch (mainModule) {
        case NodeIdentity::Phi: return side == ChainSide::Left ? Rules(kPhiLeft) : Rules(kPhiRight);
        case NodeIdentity::Arr: return side == ChainSide::Left ? Rules(kArrLeft) : Rules(kArrRight);
        case NodeIdentity::Bank:
            return side == ChainSide::Left ? Rules(kBankLeft) : Rules(kBankRight);
        case NodeIdentity::Spike:
            return side == ChainSide::Left ? Rules(kSpikeLeft) : Rules(kSpikeRight);
        case NodeIdentity::Via: return side == ChainSide::Left ? Rules(kViaLeft) : Rules(kViaRight);
        case NodeIdentity::Groover: return side == ChainSide::Left ? Rules(kGrooverLeft) : Rules();
        default: return {};
    }
}

const SatelliteRule* satelliteRule(NodeIdentity satellite)
{
    for (const auto& rule : kSatelliteRules) {
        if (rule.satellite == satellite) { return &rule; }
    }
    return nullptr;
}

bool isHome(NodeIdentity identity)
{
    return std::any_of(kSatelliteRules.begin(), kSatelliteRules.end(),
                       [identity](const SatelliteRule& rule) { return rule.home == identity; });
}

std::optional<std::size_t> selectMainModule(std::string_view identities)
{
    for (const auto rule : topology::main_module_rules::kMainModuleRules) {
        if (auto winner = rule(identities)) { return winner; }
    }
    return std::nullopt;
}

bool canBeMainModule(NodeIdentity identity)
{
    const char encodedIdentity = static_cast<char>(identity);
    return selectMainModule(std::string_view(&encodedIdentity, 1)).has_value();
}

std::vector<ChainPlan> planChains(std::span<const NodeIdentity> identities)
{
    std::vector<ChainPlan> result;
    std::deque<Range> remaining{{0, identities.size()}};

    while (!remaining.empty()) {
        const auto [begin, end] = remaining.front();
        remaining.pop_front();
        if (begin == end) { continue; }

        std::string identityString;
        identityString.reserve(end - begin);
        for (auto index = begin; index < end; ++index) {
            identityString.push_back(static_cast<char>(identities[index]));
        }

        const auto relativeMainModule = selectMainModule(identityString);
        if (!relativeMainModule) {
            remaining.push_front(Range{begin + 1, end});
            continue;
        }

        const auto mainModule = begin + *relativeMainModule;
        ChainPlan chain;
        chain.mainModule = mainModule;

        const auto leftRules = chainRules(identities[mainModule], ChainSide::Left);
        std::array<std::size_t, 256> leftCounts{};
        auto acceptedBegin = mainModule;
        while (acceptedBegin > begin) {
            const auto identity = identities[acceptedBegin - 1];
            const auto* rule = findRule(leftRules, identity);
            auto& count = leftCounts[static_cast<unsigned char>(identity)];
            if (rule == nullptr || count == rule->maximum) { break; }
            ++count;
            --acceptedBegin;
            chain.left.push_back(acceptedBegin);
        }

        const auto rightRules = chainRules(identities[mainModule], ChainSide::Right);
        std::array<std::size_t, 256> rightCounts{};
        auto acceptedEnd = mainModule + 1;
        while (acceptedEnd < end) {
            const auto identity = identities[acceptedEnd];
            const auto* rule = findRule(rightRules, identity);
            auto& count = rightCounts[static_cast<unsigned char>(identity)];
            if (rule == nullptr || count == rule->maximum) { break; }
            ++count;
            chain.right.push_back(acceptedEnd);
            ++acceptedEnd;
        }

        result.push_back(std::move(chain));
        if (acceptedEnd < end) { remaining.push_front(Range{acceptedEnd, end}); }
        if (begin < acceptedBegin) { remaining.push_front(Range{begin, acceptedBegin}); }
    }

    return result;
}
