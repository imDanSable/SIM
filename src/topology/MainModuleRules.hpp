#pragma once

#include <array>
#include <optional>
#include <string_view>

namespace topology::main_module_rules {

using MainModuleRule = std::optional<std::size_t> (*)(std::string_view);

constexpr std::optional<std::size_t> electAfterPrefix(std::string_view identities,
                                                      std::string_view allowed,
                                                      char mainIdentity)
{
    std::size_t index = 0;
    while (index < identities.size() && allowed.find(identities[index]) != std::string_view::npos) {
        ++index;
    }
    if (index < identities.size() && identities[index] == mainIdentity) { return index; }
    return std::nullopt;
}

constexpr std::optional<std::size_t> electPhi(std::string_view identities)
{ return electAfterPrefix(identities, "RIM", 'P'); }

constexpr std::optional<std::size_t> electArr(std::string_view identities)
{ return electAfterPrefix(identities, "RI", 'A'); }

constexpr std::optional<std::size_t> electBank(std::string_view identities)
{ return electAfterPrefix(identities, "RI", 'B'); }

constexpr std::optional<std::size_t> electSpike(std::string_view identities)
{ return electAfterPrefix(identities, "RIM", 'S'); }

constexpr std::optional<std::size_t> electVia(std::string_view identities)
{ return electAfterPrefix(identities, "RI", 'V'); }

constexpr std::optional<std::size_t> electGroover(std::string_view identities)
{ return electAfterPrefix(identities, "LK", 'C'); }

constexpr std::optional<std::size_t> electMft(std::string_view identities)
{ return electAfterPrefix(identities, "", 'T'); }

inline constexpr std::array<MainModuleRule, 7> kMainModuleRules{
    &electPhi, &electArr, &electBank, &electSpike, &electVia, &electGroover, &electMft,
};

}  // namespace topology::main_module_rules
