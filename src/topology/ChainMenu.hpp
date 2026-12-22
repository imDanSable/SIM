#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "Chain.hpp"

namespace rack {
namespace ui {
struct Menu;
}
namespace app {
struct ModuleWidget;
}
}  // namespace rack

class Connectable;

bool openChainAddMenu(rack::app::ModuleWidget* widget, ChainSide side);
void serviceDefaultChainInsertion(rack::app::ModuleWidget* widget);
void appendChainContextMenu(rack::ui::Menu* menu, Connectable* module);

struct ChainMemberCount {
    NodeIdentity identity{};
    std::size_t count = 0;
};

struct ChainMenuChoice {
    NodeIdentity identity{};
    ChainSide side = ChainSide::Left;
    bool enabled = false;

    bool operator==(const ChainMenuChoice&) const = default;
};

[[nodiscard]] inline std::vector<ChainMenuChoice> chainMenuChoices(
    NodeIdentity mainModule,
    bool electedMain,
    std::span<const ChainMemberCount> leftCounts,
    std::span<const ChainMemberCount> rightCounts)
{
    std::vector<ChainMenuChoice> choices;
    if (!electedMain) { return choices; }

    const auto appendSide = [&](ChainSide side, std::span<const ExpanderRule> rules,
                                std::span<const ChainMemberCount> counts) {
        for (const auto& rule : rules) {
            if (rule.identity == mainModule) { continue; }
            std::size_t count = 0;
            for (const auto& entry : counts) {
                if (entry.identity == rule.identity) { count += entry.count; }
            }
            choices.push_back(ChainMenuChoice{rule.identity, side, count < rule.maximum});
        }
    };

    appendSide(ChainSide::Left, chainRules(mainModule, ChainSide::Left), leftCounts);
    appendSide(ChainSide::Right, chainRules(mainModule, ChainSide::Right), rightCounts);
    return choices;
}

[[nodiscard]] inline bool offersSetChainAsDefault(NodeIdentity identity, bool electedMain)
{
    if (!electedMain) { return false; }
    return !chainRules(identity, ChainSide::Left).empty() ||
           !chainRules(identity, ChainSide::Right).empty();
}

inline constexpr int kDefaultChainStepWait = 8;

struct DefaultChainWait {
    int left = kDefaultChainStepWait;

    bool due() noexcept
    {
        if (left < 0) { return false; }
        if (left > 0) {
            --left;
            return false;
        }
        left = -1;
        return true;
    }
};

template <typename T>
[[nodiscard]] inline constexpr T* chainInsertionAnchor(T* mainWidget,
                                                       T* publishedFarthest,
                                                       T* batchAnchor)
{
    if (batchAnchor != nullptr) { return batchAnchor; }
    if (publishedFarthest != nullptr) { return publishedFarthest; }
    return mainWidget;
}
