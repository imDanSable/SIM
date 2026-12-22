#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace arr {

std::string getFractionalString(float value, int numerator, int denominator);

float getVoctFromNote(std::string_view noteName, float onErrorVal);

std::string getNoteFromVoct(int rootNote, bool majorScale, int noteNumber);

enum class KeyMode : std::uint8_t {
    Major = 0,
    NaturalMinor = 1,
};

std::string spellInKey(int noteNumber, int rootNote, KeyMode mode);

}  // namespace arr
