#include "ChainDefaults.hpp"

#include <array>
#include <optional>
#include <utility>

namespace {
using Defaults = std::array<std::optional<ChainDefault>, 256>;

Defaults& defaults()
{
    static Defaults value;
    return value;
}

std::size_t indexOf(NodeIdentity identity)
{ return static_cast<unsigned char>(identity); }

bool hasChainPolicy(NodeIdentity mainModule)
{
    return !chainRules(mainModule, ChainSide::Left).empty() ||
           !chainRules(mainModule, ChainSide::Right).empty();
}

bool sideIsValid(NodeIdentity mainModule, ChainSide side, std::span<const NodeIdentity> members)
{
    std::array<std::size_t, 256> counts{};
    const auto rules = chainRules(mainModule, side);
    for (const auto member : members) {
        const ExpanderRule* matchingRule = nullptr;
        for (const auto& rule : rules) {
            if (rule.identity == member) {
                matchingRule = &rule;
                break;
            }
        }
        if (!matchingRule) { return false; }
        auto& count = counts.at(indexOf(member));
        ++count;
        if (count > matchingRule->maximum) { return false; }
    }
    return true;
}

constexpr std::array kSavedMainOrder{
    NodeIdentity::Phi,   NodeIdentity::Arr, NodeIdentity::Bank,
    NodeIdentity::Spike, NodeIdentity::Via, NodeIdentity::Groover,
};

static_assert(static_cast<char>(NodeIdentity::Via) == 'V');
static_assert(static_cast<char>(NodeIdentity::Phi) == 'P');
static_assert(static_cast<char>(NodeIdentity::Arr) == 'A');
static_assert(static_cast<char>(NodeIdentity::InX) == 'I');
static_assert(static_cast<char>(NodeIdentity::OutX) == 'O');
static_assert(static_cast<char>(NodeIdentity::Spike) == 'S');
static_assert(static_cast<char>(NodeIdentity::Bank) == 'B');
static_assert(static_cast<char>(NodeIdentity::GaitX) == 'G');
static_assert(static_cast<char>(NodeIdentity::ModX) == 'M');
static_assert(static_cast<char>(NodeIdentity::ReX) == 'R');
static_assert(static_cast<char>(NodeIdentity::Groover) == 'C');
static_assert(static_cast<char>(NodeIdentity::SubX) == 'L');
static_assert(static_cast<char>(NodeIdentity::GrooverChoke) == 'K');
}  // namespace

bool isValidChainDefault(NodeIdentity mainModule, const ChainDefault& value)
{
    return hasChainPolicy(mainModule) && sideIsValid(mainModule, ChainSide::Left, value.left) &&
           sideIsValid(mainModule, ChainSide::Right, value.right);
}

const ChainDefault& chainDefault(NodeIdentity mainModule)
{
    static const ChainDefault empty;
    const auto& value = defaults().at(indexOf(mainModule));
    return value ? *value : empty;
}

bool setChainDefault(NodeIdentity mainModule, ChainDefault value)
{
    if (!isValidChainDefault(mainModule, value)) { return false; }
    auto& destination = defaults().at(indexOf(mainModule));
    if (value.left.empty() && value.right.empty()) { destination = std::nullopt; }
    else {
        destination = std::move(value);
    }
    return true;
}

void clearChainDefaults()
{
    for (auto& value : defaults()) {
        value = std::nullopt;
    }
}

std::vector<StoredChainDefault> saveChainDefaults()
{
    std::vector<StoredChainDefault> rows;
    for (const auto mainModule : kSavedMainOrder) {
        const auto& value = chainDefault(mainModule);
        if (value.left.empty() && value.right.empty()) { continue; }
        rows.push_back(StoredChainDefault{mainModule, value});
    }
    return rows;
}

void loadChainDefaults(std::span<const StoredChainDefault> rows)
{
    clearChainDefaults();
    for (const auto& row : rows) {
        static_cast<void>(setChainDefault(row.mainModule, row.chain));
    }
}
