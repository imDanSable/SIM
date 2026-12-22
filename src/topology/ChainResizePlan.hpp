#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

#include "Chain.hpp"

namespace topology::chain_resize {

struct Box {
    std::int64_t moduleId;
    float x;
    float y;
    float width;
};

struct Move {
    std::int64_t moduleId;
    float x;
};

struct Plan {
    std::vector<Move> moves;
    float x = 0.0F;
};

[[nodiscard]] inline Plan plan(const Box& own,
                               float newWidth,
                               ChainSide side,
                               std::span<const Box> others,
                               std::span<const std::int64_t> chain)
{
    const bool left = side == ChainSide::Left;
    const float right = own.x + own.width;
    std::vector<Box> row;
    for (const Box& box : others) {
        if (box.y == own.y && (left ? box.x < own.x : box.x >= right)) { row.push_back(box); }
    }
    std::sort(row.begin(), row.end(),
              [left](const Box& a, const Box& b) { return left ? a.x > b.x : a.x < b.x; });

    const float change = newWidth - own.width;
    Plan result;
    result.x = left ? own.x - change : own.x;
    if (change < 0.0F) {
        float edge = left ? own.x : right;
        for (const Box& box : row) {
            const bool member = std::find(chain.begin(), chain.end(), box.moduleId) != chain.end();
            if (!member || (left ? box.x + box.width : box.x) != edge) { break; }
            result.moves.push_back({box.moduleId, left ? box.x - change : box.x + change});
            edge = left ? box.x : box.x + box.width;
        }
        return result;
    }
    float edge = left ? result.x : own.x + newWidth;
    for (const Box& box : row) {
        if (left ? box.x + box.width <= edge : box.x >= edge) { break; }
        const float moved = left ? edge - box.width : edge;
        result.moves.push_back({box.moduleId, moved});
        edge = left ? moved : moved + box.width;
    }
    return result;
}

}  // namespace topology::chain_resize
