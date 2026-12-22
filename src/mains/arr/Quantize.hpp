#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../../helpers/VoltageSpan.hpp"

namespace arr {

using VoltageMagnitude = voltage::Magnitude;
inline constexpr std::pair<float, float> voltageBounds(VoltageMagnitude magnitude, bool bipolar)
{ return voltage::bounds(magnitude, bipolar); }

inline bool migrateLegacyVoltageRange(int ordinal, VoltageMagnitude& magnitude, bool& bipolar)
{ return voltage::migrateLegacyRange(ordinal, magnitude, bipolar); }

inline constexpr std::uint8_t kMaxNumerator = 15;
inline constexpr std::uint8_t kMaxDenominator = 16;

enum class QuantTo : std::uint8_t {
    None = 0,
    ChromaticNotes = 1,
    MinorScale = 2,
    MajorScale = 3,
    MinorPentatonic = 4,
    MajorPentatonic = 5,
    BluesMinor = 6,
    Dorian = 7,
    Mixolydian = 8,
    HarmonicMinor = 9,
    Phrygian = 10,
    Lydian = 11,
    WholeVolts = 12,
    TenSixteenth = 13,
    Fractions = 14,
};

enum class QuantizeFamily : std::uint8_t {
    Off = 0,
    Scale = 1,
    Fraction = 2,
    RangedFraction = 3,
};

inline constexpr std::uint8_t kScaleTypeCount = 11;

inline constexpr std::array<QuantTo, kScaleTypeCount> kScaleTypes{{
    QuantTo::ChromaticNotes,
    QuantTo::MinorScale,
    QuantTo::MajorScale,
    QuantTo::MinorPentatonic,
    QuantTo::MajorPentatonic,
    QuantTo::BluesMinor,
    QuantTo::Dorian,
    QuantTo::Mixolydian,
    QuantTo::HarmonicMinor,
    QuantTo::Phrygian,
    QuantTo::Lydian,
}};

inline bool isScaleQuantTo(QuantTo mode)
{
    const auto v = static_cast<std::uint8_t>(mode);
    return v >= static_cast<std::uint8_t>(QuantTo::ChromaticNotes) &&
           v <= static_cast<std::uint8_t>(QuantTo::Lydian);
}

inline int scaleTypeIndex(QuantTo mode)
{
    if (!isScaleQuantTo(mode)) { return 0; }
    return static_cast<int>(mode) - static_cast<int>(QuantTo::ChromaticNotes);
}

inline const char* scaleTypeFullName(QuantTo mode)
{
    switch (mode) {
        case QuantTo::ChromaticNotes: return "Chromatic";
        case QuantTo::MinorScale: return "Minor";
        case QuantTo::MajorScale: return "Major";
        case QuantTo::MinorPentatonic: return "Minor Pentatonic";
        case QuantTo::MajorPentatonic: return "Major Pentatonic";
        case QuantTo::BluesMinor: return "Blues Minor";
        case QuantTo::Dorian: return "Dorian";
        case QuantTo::Mixolydian: return "Mixolydian";
        case QuantTo::HarmonicMinor: return "Harmonic Minor";
        case QuantTo::Phrygian: return "Phrygian";
        case QuantTo::Lydian: return "Lydian";
        case QuantTo::None:
        case QuantTo::WholeVolts:
        case QuantTo::TenSixteenth:
        case QuantTo::Fractions: break;
    }
    return "";
}

inline const char* rootNoteSharpLabel(int note)
{
    static constexpr const char* kLabels[12] = {"C",  "C#", "D",  "D#", "E",  "F",
                                                "F#", "G",  "G#", "A",  "A#", "B"};
    if (note < 0 || note > 11) { return ""; }
    return kLabels[note];
}

enum class FormatKind : std::uint8_t {
    RawVolts,
    Fractions,
    Spn,
};

struct QuantizeSettings {
    QuantTo mode = QuantTo::None;
    int rootNote = 0;
    int numerator = 1;
    int denominator = 1;
    bool fractionRelative = false;
    float minVoltage = 0.0F;
    float maxVoltage = 10.0F;
};

struct QuantizerControls {
    QuantTo scaleType = QuantTo::ChromaticNotes;
    int rootNote = 0;
    int numerator = 1;
    int denominator = 1;
    VoltageMagnitude magnitude = VoltageMagnitude::Ten;
    bool bipolar = false;

    constexpr bool operator==(const QuantizerControls&) const = default;
};

constexpr std::uint32_t packQuantizerControls(const QuantizerControls& controls)
{
    return static_cast<std::uint32_t>(controls.scaleType) |
           (static_cast<std::uint32_t>(controls.rootNote) << 4U) |
           (static_cast<std::uint32_t>(controls.numerator) << 8U) |
           (static_cast<std::uint32_t>(controls.denominator) << 12U) |
           (static_cast<std::uint32_t>(controls.magnitude) << 17U) |
           (static_cast<std::uint32_t>(controls.bipolar) << 20U);
}

constexpr QuantizerControls unpackQuantizerControls(std::uint32_t word)
{
    return {.scaleType = static_cast<QuantTo>(word & 15U),
            .rootNote = static_cast<int>((word >> 4U) & 15U),
            .numerator = static_cast<int>((word >> 8U) & 15U),
            .denominator = static_cast<int>((word >> 12U) & 31U),
            .magnitude = static_cast<VoltageMagnitude>((word >> 17U) & 7U),
            .bipolar = ((word >> 20U) & 1U) != 0};
}

inline constexpr QuantizerControls kWidestQuantizerControls{.scaleType = QuantTo::Fractions,
                                                            .rootNote = 11,
                                                            .numerator = kMaxNumerator,
                                                            .denominator = kMaxDenominator,
                                                            .magnitude = VoltageMagnitude::Ten,
                                                            .bipolar = true};
static_assert(unpackQuantizerControls(packQuantizerControls(kWidestQuantizerControls)) ==
              kWidestQuantizerControls);
static_assert(unpackQuantizerControls(packQuantizerControls({})) == QuantizerControls{});
static_assert(static_cast<unsigned>(QuantTo::Fractions) <= 15U);
static_assert(voltage::kMagnitudeCount - 1 <= 7);

struct ParseResult {
    bool ok = false;
    float value = 0.0F;
};

class QuantizeRuntime {
   public:
    QuantizeRuntime() = default;
    explicit QuantizeRuntime(const QuantizeSettings& settings)
    { configure(settings); }

    void configure(const QuantizeSettings& settings);
    float quantize(float value) const;
    void quantize(std::span<const float> inputs, std::span<float> outputs) const;
    const QuantizeSettings& settings() const
    { return settings_; }

   private:
    enum class Strategy : std::uint8_t { Passthrough, Stepped, Scale };

    QuantizeSettings settings_{};
    Strategy strategy_ = Strategy::Passthrough;
    float step_ = 0.0F;
    float rootOffset_ = 0.0F;
    std::span<const float> scaleIntervals_;
    std::array<std::int8_t, 24> scaleSemitoneOffsetTable_{};
    bool useScaleLookupTable_ = false;
};

struct StepNudgeTable {
    std::vector<float> values;
    float averageStep = 0.0F;
};

StepNudgeTable buildStepNudgeTable(const QuantizeSettings& settings);
float nudgeStepValue(const StepNudgeTable& table, float current, int direction);

std::string formatValue(float value, const QuantizeSettings& settings, FormatKind kind);
ParseResult parseValue(std::string_view text, const QuantizeSettings& settings, FormatKind kind);

float quantizeValue(float value, const QuantizeSettings& settings);

bool usesMajorSpelling(QuantTo mode);

std::span<const float> getScaleIntervals(QuantTo quantTo);

}  // namespace arr
