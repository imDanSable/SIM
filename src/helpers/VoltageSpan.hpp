#pragma once

#include <algorithm>
#include <cstdint>
#include <utility>

namespace voltage {

enum class Magnitude : std::uint8_t { One = 0, Two = 1, Three = 2, Five = 3, Ten = 4 };

inline constexpr std::uint8_t kMagnitudeCount = 5;

inline constexpr float magnitudeVolts(Magnitude magnitude)
{
    switch (magnitude) {
        case Magnitude::One: return 1.0F;
        case Magnitude::Two: return 2.0F;
        case Magnitude::Three: return 3.0F;
        case Magnitude::Five: return 5.0F;
        case Magnitude::Ten: return 10.0F;
    }
    return 10.0F;
}

inline constexpr std::pair<float, float> bounds(Magnitude magnitude, bool bipolar)
{
    const float volts = magnitudeVolts(magnitude);
    return bipolar ? std::pair{-volts, volts} : std::pair{0.0F, volts};
}

inline float carry(float value, float fromMagnitude, std::pair<float, float> to)
{ return std::clamp(value * (to.second / fromMagnitude), to.first, to.second); }

inline bool migrateLegacyRange(int ordinal, Magnitude& magnitude, bool& bipolar)
{
    switch (ordinal) {
        case 0:
            magnitude = Magnitude::Ten;
            bipolar = false;
            return true;
        case 1:
            magnitude = Magnitude::Five;
            bipolar = false;
            return true;
        case 2:
            magnitude = Magnitude::Three;
            bipolar = false;
            return true;
        case 3:
            magnitude = Magnitude::One;
            bipolar = false;
            return true;
        case 4:
            magnitude = Magnitude::Ten;
            bipolar = true;
            return true;
        case 5:
            magnitude = Magnitude::Five;
            bipolar = true;
            return true;
        case 6:
            magnitude = Magnitude::Three;
            bipolar = true;
            return true;
        case 7:
            magnitude = Magnitude::One;
            bipolar = true;
            return true;
        default: return false;
    }
}

}  // namespace voltage
