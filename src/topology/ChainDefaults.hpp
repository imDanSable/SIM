#pragma once

#include <span>
#include <vector>

#include "Chain.hpp"

struct ChainDefault {
    std::vector<NodeIdentity> left;
    std::vector<NodeIdentity> right;

    bool operator==(const ChainDefault&) const = default;
};

bool isValidChainDefault(NodeIdentity mainModule, const ChainDefault& value);
const ChainDefault& chainDefault(NodeIdentity mainModule);
bool setChainDefault(NodeIdentity mainModule, ChainDefault value);
void clearChainDefaults();

struct StoredChainDefault {
    NodeIdentity mainModule{};
    ChainDefault chain;

    bool operator==(const StoredChainDefault&) const = default;
};

std::vector<StoredChainDefault> saveChainDefaults();
void loadChainDefaults(std::span<const StoredChainDefault> rows);
