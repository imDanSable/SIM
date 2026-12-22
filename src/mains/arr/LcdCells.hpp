#pragma once

#include "Quantize.hpp"

#include <array>
#include <cstddef>
#include <string>

namespace arr::lcd {

enum class Role { Off, Scale, Fraction };
enum class Cell { TypeNumerator, RootDenominator };

inline Role roleFor(QuantizeFamily family)
{
    switch (family) {
        case QuantizeFamily::Off: return Role::Off;
        case QuantizeFamily::Scale: return Role::Scale;
        case QuantizeFamily::Fraction:
        case QuantizeFamily::RangedFraction: return Role::Fraction;
    }
    return Role::Off;
}

inline int optionCount(Role role, Cell cell)
{
    switch (role) {
        case Role::Off: return 0;
        case Role::Scale: return cell == Cell::TypeNumerator ? kScaleTypeCount : 12;
        case Role::Fraction: return cell == Cell::TypeNumerator ? kMaxNumerator : kMaxDenominator;
    }
    return 0;
}

inline const char* title(Role role, Cell cell)
{
    switch (role) {
        case Role::Off: return "";
        case Role::Scale: return cell == Cell::TypeNumerator ? "type" : "root";
        case Role::Fraction: return cell == Cell::TypeNumerator ? "num" : "den";
    }
    return "";
}

inline std::string optionLabel(Role role, Cell cell, int i)
{
    if (i < 0 || i >= optionCount(role, cell)) { return ""; }
    if (role == Role::Scale) {
        return cell == Cell::TypeNumerator
                   ? scaleTypeFullName(kScaleTypes[static_cast<std::size_t>(i)])
                   : rootNoteSharpLabel(i);
    }
    return std::to_string(i + 1);
}

inline std::string cellText(Role role, Cell cell, int i)
{
    if (i < 0 || i >= optionCount(role, cell)) { return ""; }
    if (role == Role::Scale && cell == Cell::TypeNumerator) {
        static constexpr std::array<const char*, kScaleTypeCount> kNames{
            "CHR", "MIN", "MAJ", "MNP", "MJP", "BLU", "DOR", "MIX", "HAR", "PHR", "LYD"};
        return kNames[static_cast<std::size_t>(i)];
    }
    return optionLabel(role, cell, i);
}

}  // namespace arr::lcd
