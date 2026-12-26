#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

enum class NodeIdentity : char {
    Via = 'V',
    Phi = 'P',
    Arr = 'A',
    InX = 'I',
    OutX = 'O',
    Spike = 'S',
    Bank = 'B',
    GaitX = 'G',
    ModX = 'M',
    ReX = 'R',
    Groover = 'C',
    SubX = 'L',
    GrooverChoke = 'K',
    GrooverChannel = 'H',
    Mft = 'T',
    MftBank = 'D',
    MftPoly = 'Y',
};

enum class ChainSide : unsigned char { Left, Right };

struct ChainPlan {
    std::size_t mainModule = 0;
    std::vector<std::size_t> left;
    std::vector<std::size_t> right;
};

struct ExpanderRule {
    NodeIdentity identity = NodeIdentity::ReX;
    std::size_t maximum = 0;
};

struct SatelliteRule {
    NodeIdentity satellite = NodeIdentity::GrooverChannel;
    NodeIdentity home = NodeIdentity::Groover;
    static constexpr int kShared = 0;
    int seats = kShared;
};

std::optional<std::size_t> selectMainModule(std::string_view identities);
bool canBeMainModule(NodeIdentity identity);
std::span<const ExpanderRule> chainRules(NodeIdentity mainModule, ChainSide side);
std::vector<ChainPlan> planChains(std::span<const NodeIdentity> identities);
const SatelliteRule* satelliteRule(NodeIdentity satellite);
bool isHome(NodeIdentity identity);
