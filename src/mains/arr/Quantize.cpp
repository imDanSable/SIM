#include "Quantize.hpp"

#include "../../helpers/SelectionQuantize.hpp"
#include "NoteNames.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace arr {
namespace {

constexpr float kMinorScale[] = {0.0F,         2.0F / 12.0F, 3.0F / 12.0F,  5.0F / 12.0F,
                                 7.0F / 12.0F, 8.0F / 12.0F, 10.0F / 12.0F, 1.0F};
constexpr float kMajorScale[] = {0.0F,         2.0F / 12.0F, 4.0F / 12.0F,  5.0F / 12.0F,
                                 7.0F / 12.0F, 9.0F / 12.0F, 11.0F / 12.0F, 1.0F};
constexpr float kMinorPentatonic[] = {0.0F,         3.0F / 12.0F,  5.0F / 12.0F,
                                      7.0F / 12.0F, 10.0F / 12.0F, 1.0F};
constexpr float kMajorPentatonic[] = {0.0F,         2.0F / 12.0F, 4.0F / 12.0F,
                                      7.0F / 12.0F, 9.0F / 12.0F, 1.0F};
constexpr float kBluesMinor[] = {0.0F,         3.0F / 12.0F,  5.0F / 12.0F, 6.0F / 12.0F,
                                 7.0F / 12.0F, 10.0F / 12.0F, 1.0F};
constexpr float kDorian[] = {0.0F,         2.0F / 12.0F, 3.0F / 12.0F,  5.0F / 12.0F,
                             7.0F / 12.0F, 9.0F / 12.0F, 10.0F / 12.0F, 1.0F};
constexpr float kMixolydian[] = {0.0F,         2.0F / 12.0F, 4.0F / 12.0F,  5.0F / 12.0F,
                                 7.0F / 12.0F, 9.0F / 12.0F, 10.0F / 12.0F, 1.0F};
constexpr float kHarmonicMinor[] = {0.0F,         2.0F / 12.0F, 3.0F / 12.0F,  5.0F / 12.0F,
                                    7.0F / 12.0F, 8.0F / 12.0F, 11.0F / 12.0F, 1.0F};
constexpr float kPhrygian[] = {0.0F,         1.0F / 12.0F, 3.0F / 12.0F,  5.0F / 12.0F,
                               7.0F / 12.0F, 8.0F / 12.0F, 10.0F / 12.0F, 1.0F};
constexpr float kLydian[] = {0.0F,         2.0F / 12.0F, 4.0F / 12.0F,  6.0F / 12.0F,
                             7.0F / 12.0F, 9.0F / 12.0F, 11.0F / 12.0F, 1.0F};

std::string formatFixed(float value, int precision)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(precision) << value;
    return out.str();
}

std::string formatSig(float value, int precision)
{
    std::ostringstream out;
    out << std::setprecision(precision) << value;
    return out.str();
}

std::string_view trim(std::string_view text)
{
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
        text.remove_suffix(1);
    }
    return text;
}

bool parseInt(std::string_view text, int& value)
{
    text = trim(text);
    if (text.empty()) { return false; }
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc() && result.ptr == end;
}

bool parseFloat(std::string_view text, float& value)
{
    text = trim(text);
    if (text.empty()) { return false; }
    std::string buffer(text);
    char* end = nullptr;
    errno = 0;
    value = std::strtof(buffer.c_str(), &end);
    if (errno == ERANGE || end == buffer.c_str() || *end != '\0') { return false; }
    return true;
}

bool parseFractionPattern(std::string_view text, int& n, int& numerator, int& denominator)
{
    const size_t star = text.find('*');
    const size_t slash = text.find('/');
    if (star == std::string_view::npos || slash == std::string_view::npos || slash <= star) {
        return false;
    }
    const std::string_view nPart = text.substr(0, star);
    const std::string_view numeratorPart = text.substr(star + 1, slash - star - 1);
    const std::string_view denominatorPart = text.substr(slash + 1);
    return parseInt(nPart, n) && parseInt(numeratorPart, numerator) &&
           parseInt(denominatorPart, denominator) && denominator != 0;
}

bool parseRelativeFractionPattern(std::string_view text, int& n, float& step)
{
    const size_t star = text.find('*');
    if (star == std::string_view::npos) { return false; }
    std::string_view nPart = text.substr(0, star);
    std::string_view stepPart = text.substr(star + 1);
    stepPart = trim(stepPart);
    if (!stepPart.empty() && (stepPart.back() == 'V' || stepPart.back() == 'v')) {
        stepPart.remove_suffix(1);
    }
    return parseInt(nPart, n) && parseFloat(stepPart, step);
}

float resolveFractionStep(const QuantizeSettings& settings)
{
    if (!settings.fractionRelative) { return 0.0F; }
    if (settings.numerator <= 0 || settings.denominator <= 0) { return 0.0F; }
    return (static_cast<float>(settings.numerator) / static_cast<float>(settings.denominator)) *
           settings.maxVoltage;
}

float roundToStep(float value, float step)
{
    if (step <= 0.0F) { return value; }
    return std::round(value / step) * step;
}

float quantizeScaleClosest(float value, std::span<const float> intervals, float rootOffset)
{
    if (intervals.empty()) { return value; }
    value -= rootOffset;
    const float quantized = helpers::quantize::octaveFoldToSelections(
        value, intervals.data(), static_cast<int>(intervals.size()),
        helpers::quantize::Direction::Closest);
    return quantized + rootOffset;
}

int floorDiv(int value, int divisor)
{
    const int quotient = value / divisor;
    const int remainder = value % divisor;
    if (remainder < 0) { return quotient - 1; }
    return quotient;
}

int floorMod(int value, int divisor)
{ return value - (floorDiv(value, divisor) * divisor); }

constexpr int kScaleLookupBins = 24;

std::array<std::int8_t, kScaleLookupBins> buildClosestScaleSemitoneOffsetTable(
    std::span<const float> intervals)
{
    std::array<std::int8_t, kScaleLookupBins> table{};
    for (int i = 0; i < kScaleLookupBins; ++i) {
        const float sample = (static_cast<float>(i) + 0.5F) / static_cast<float>(kScaleLookupBins);
        const float quantized = quantizeScaleClosest(sample, intervals, 0.0F);
        const int semitoneOffset = static_cast<int>(std::round(quantized * 12.0F));
        table[static_cast<size_t>(i)] = static_cast<std::int8_t>(semitoneOffset);
    }
    return table;
}

float quantizeScaleLookup(float value,
                          const std::array<std::int8_t, kScaleLookupBins>& semitoneOffsets,
                          float rootOffset)
{
    const float shifted = value - rootOffset;
    const int range = static_cast<int>(std::floor(shifted * static_cast<float>(kScaleLookupBins)));
    const int octave = floorDiv(range, kScaleLookupBins);
    const int index = floorMod(range, kScaleLookupBins);
    const int semitoneOffset = semitoneOffsets[static_cast<size_t>(index)];
    const int note = (octave * 12) + semitoneOffset;
    return (static_cast<float>(note) / 12.0F) + rootOffset;
}

void addScaleValues(std::set<float>& vals,
                    std::span<const float> scale,
                    int rootNote,
                    float minV,
                    float maxV)
{
    const float rootOffset = static_cast<float>(rootNote) / 12.0F;
    const int loOctave = static_cast<int>(std::floor(minV - rootOffset));
    const int hiOctave = static_cast<int>(std::ceil(maxV - rootOffset));
    for (int oct = loOctave; oct <= hiOctave; ++oct) {
        for (float interval : scale) {
            if (interval >= 1.0F) { continue; }
            const float v = static_cast<float>(oct) + interval + rootOffset;
            if (v >= minV && v <= maxV) { vals.insert(v); }
        }
    }
}

}  // namespace

std::span<const float> getScaleIntervals(QuantTo quantTo)
{
    switch (quantTo) {
        case QuantTo::MinorScale:
            return std::span<const float>(kMinorScale, std::size(kMinorScale));
        case QuantTo::MajorScale:
            return std::span<const float>(kMajorScale, std::size(kMajorScale));
        case QuantTo::MinorPentatonic:
            return std::span<const float>(kMinorPentatonic, std::size(kMinorPentatonic));
        case QuantTo::MajorPentatonic:
            return std::span<const float>(kMajorPentatonic, std::size(kMajorPentatonic));
        case QuantTo::BluesMinor:
            return std::span<const float>(kBluesMinor, std::size(kBluesMinor));
        case QuantTo::Dorian: return std::span<const float>(kDorian, std::size(kDorian));
        case QuantTo::Mixolydian:
            return std::span<const float>(kMixolydian, std::size(kMixolydian));
        case QuantTo::HarmonicMinor:
            return std::span<const float>(kHarmonicMinor, std::size(kHarmonicMinor));
        case QuantTo::Phrygian: return std::span<const float>(kPhrygian, std::size(kPhrygian));
        case QuantTo::Lydian: return std::span<const float>(kLydian, std::size(kLydian));
        case QuantTo::None:
        case QuantTo::ChromaticNotes:
        case QuantTo::WholeVolts:
        case QuantTo::TenSixteenth:
        case QuantTo::Fractions: return {};
    }
    return {};
}

bool usesMajorSpelling(QuantTo mode)
{
    switch (mode) {
        case QuantTo::MinorScale:
        case QuantTo::MinorPentatonic:
        case QuantTo::BluesMinor:
        case QuantTo::Dorian:
        case QuantTo::HarmonicMinor:
        case QuantTo::Phrygian: return false;
        case QuantTo::MajorScale:
        case QuantTo::MajorPentatonic:
        case QuantTo::Mixolydian:
        case QuantTo::Lydian:
        case QuantTo::ChromaticNotes:
        case QuantTo::WholeVolts:
        case QuantTo::TenSixteenth:
        case QuantTo::Fractions:
        case QuantTo::None: return true;
    }
    return true;
}

float quantizeValue(float value, const QuantizeSettings& settings)
{
    QuantizeRuntime runtime(settings);
    return runtime.quantize(value);
}

void QuantizeRuntime::configure(const QuantizeSettings& settings)
{
    settings_ = settings;
    scaleIntervals_ = {};
    step_ = 0.0F;
    rootOffset_ = 0.0F;
    useScaleLookupTable_ = false;
    scaleSemitoneOffsetTable_.fill(0);

    switch (settings.mode) {
        case QuantTo::None: strategy_ = Strategy::Passthrough; break;
        case QuantTo::WholeVolts:
            strategy_ = Strategy::Stepped;
            step_ = 1.0F;
            break;
        case QuantTo::TenSixteenth:
            strategy_ = Strategy::Stepped;
            step_ = 1.0F / 1.6F;
            break;
        case QuantTo::ChromaticNotes:
            strategy_ = Strategy::Stepped;
            step_ = 1.0F / 12.0F;
            break;
        case QuantTo::Fractions:
            strategy_ = Strategy::Stepped;
            step_ = resolveFractionStep(settings);
            if (step_ <= 0.0F) {
                if (settings.numerator > 0 && settings.denominator > 0) {
                    step_ = static_cast<float>(settings.numerator) /
                            static_cast<float>(settings.denominator);
                }
                else {
                    strategy_ = Strategy::Passthrough;
                    step_ = 0.0F;
                }
            }
            break;
        case QuantTo::MinorScale:
        case QuantTo::MajorScale:
        case QuantTo::MinorPentatonic:
        case QuantTo::MajorPentatonic:
        case QuantTo::BluesMinor:
        case QuantTo::Dorian:
        case QuantTo::Mixolydian:
        case QuantTo::HarmonicMinor:
        case QuantTo::Phrygian:
        case QuantTo::Lydian:
            strategy_ = Strategy::Scale;
            scaleIntervals_ = getScaleIntervals(settings.mode);
            rootOffset_ = static_cast<float>(settings.rootNote) / 12.0F;
            if (scaleIntervals_.empty()) { strategy_ = Strategy::Passthrough; }
            else {
                scaleSemitoneOffsetTable_ = buildClosestScaleSemitoneOffsetTable(scaleIntervals_);
                useScaleLookupTable_ = true;
            }
            break;
    }
}

float QuantizeRuntime::quantize(float value) const
{
    switch (strategy_) {
        case Strategy::Passthrough: return value;
        case Strategy::Stepped: return roundToStep(value, step_);
        case Strategy::Scale: {
            if (useScaleLookupTable_) {
                return quantizeScaleLookup(value, scaleSemitoneOffsetTable_, rootOffset_);
            }
            return quantizeScaleClosest(value, scaleIntervals_, rootOffset_);
        }
    }
    return value;
}

void QuantizeRuntime::quantize(std::span<const float> inputs, std::span<float> outputs) const
{
    const std::size_t n = std::min(inputs.size(), outputs.size());
    if (n == 0) { return; }

    if (strategy_ == Strategy::Passthrough) {
        std::copy_n(inputs.begin(), n, outputs.begin());
        return;
    }

    for (std::size_t i = 0; i < n; ++i) {
        outputs[i] = quantize(inputs[i]);
    }
}

std::string formatValue(float value, const QuantizeSettings& settings, FormatKind kind)
{
    switch (kind) {
        case FormatKind::RawVolts: return formatFixed(value, 3);
        case FormatKind::Fractions: {
            if (settings.fractionRelative) {
                const float step = resolveFractionStep(settings);
                const int n = (step > 0.0F) ? static_cast<int>(std::round(value / step)) : 0;
                return std::to_string(n) + " * " + formatSig(step, 3) + "V";
            }
            return getFractionalString(value, settings.numerator, settings.denominator);
        }
        case FormatKind::Spn: {
            const float clamped = std::clamp(value, settings.minVoltage, settings.maxVoltage);
            const float quantized = quantizeValue(clamped, settings);
            const int noteNumber = static_cast<int>(std::round(quantized * 12.0F));
            if (settings.mode == QuantTo::MajorScale) {
                return spellInKey(noteNumber, settings.rootNote, KeyMode::Major);
            }
            if (settings.mode == QuantTo::MinorScale) {
                return spellInKey(noteNumber, settings.rootNote, KeyMode::NaturalMinor);
            }
            return getNoteFromVoct(settings.rootNote, usesMajorSpelling(settings.mode), noteNumber);
        }
    }
    return formatFixed(value, 3);
}

ParseResult parseValue(std::string_view text, const QuantizeSettings& settings, FormatKind kind)
{
    ParseResult result{};
    float value = 0.0F;

    switch (kind) {
        case FormatKind::RawVolts: {
            if (!parseFloat(text, value)) { return result; }
            result.ok = true;
            result.value = std::clamp(value, settings.minVoltage, settings.maxVoltage);
            return result;
        }
        case FormatKind::Fractions: {
            if (settings.fractionRelative) {
                int n = 0;
                float step = 0.0F;
                if (parseRelativeFractionPattern(text, n, step)) {
                    value = static_cast<float>(n) * step;
                    break;
                }
            }
            int n = 0;
            int numerator = 0;
            int denominator = 0;
            if (parseFractionPattern(text, n, numerator, denominator)) {
                value = static_cast<float>(n) *
                        (static_cast<float>(numerator) / static_cast<float>(denominator));
                break;
            }
            if (!parseFloat(text, value)) { return result; }
            break;
        }
        case FormatKind::Spn: {
            value = getVoctFromNote(text, NAN);
            if (std::isnan(value)) { return result; }
            break;
        }
    }

    const float clamped = std::clamp(value, settings.minVoltage, settings.maxVoltage);
    QuantizeSettings quantSettings = settings;

    switch (kind) {
        case FormatKind::Fractions: quantSettings.mode = QuantTo::Fractions; break;
        case FormatKind::Spn: break;
        case FormatKind::RawVolts:
            result.ok = true;
            result.value = clamped;
            return result;
    }

    result.ok = true;
    result.value = quantizeValue(clamped, quantSettings);
    return result;
}

StepNudgeTable buildStepNudgeTable(const QuantizeSettings& settings)
{
    std::set<float> vals;

    const int rootNote = settings.rootNote;
    const int numerator = settings.numerator;
    const int denominator = settings.denominator;
    const float minVoltage = settings.minVoltage;
    const float maxVoltage = settings.maxVoltage;

    switch (settings.mode) {
        case QuantTo::None: {
            vals.insert(minVoltage);
            vals.insert(maxVoltage);
            break;
        }
        case QuantTo::WholeVolts: {
            float v = std::ceil(minVoltage);
            if (v > minVoltage) { vals.insert(minVoltage); }
            while (v <= maxVoltage) {
                vals.insert(v);
                v += 1.0F;
            }
            if (vals.empty() || *vals.rbegin() < maxVoltage) { vals.insert(maxVoltage); }
            break;
        }
        case QuantTo::ChromaticNotes: {
            constexpr float kStep = 1.0F / 12.0F;
            float v = std::ceil(minVoltage / kStep) * kStep;
            if (v > minVoltage + 1e-6F) { vals.insert(minVoltage); }
            while (v <= maxVoltage + 1e-6F) {
                const float rounded = std::round(v * 12.0F) / 12.0F;
                if (rounded >= minVoltage && rounded <= maxVoltage) { vals.insert(rounded); }
                v += kStep;
            }
            if (vals.empty() || *vals.rbegin() < maxVoltage - 1e-6F) { vals.insert(maxVoltage); }
            break;
        }
        case QuantTo::MinorScale:
        case QuantTo::MajorScale:
        case QuantTo::MinorPentatonic:
        case QuantTo::MajorPentatonic:
        case QuantTo::BluesMinor:
        case QuantTo::Dorian:
        case QuantTo::Mixolydian:
        case QuantTo::HarmonicMinor:
        case QuantTo::Phrygian:
        case QuantTo::Lydian: {
            const auto scale = getScaleIntervals(settings.mode);
            if (!scale.empty()) { addScaleValues(vals, scale, rootNote, minVoltage, maxVoltage); }
            if (vals.empty()) {
                vals.insert(minVoltage);
                vals.insert(maxVoltage);
            }
            break;
        }
        case QuantTo::TenSixteenth: {
            constexpr float kFactor = 1.6F;
            float v = std::ceil(minVoltage * kFactor) / kFactor;
            if (v > minVoltage + 1e-6F) { vals.insert(minVoltage); }
            while (v <= maxVoltage + 1e-6F) {
                const float rounded = std::round(v * kFactor) / kFactor;
                if (rounded >= minVoltage && rounded <= maxVoltage) { vals.insert(rounded); }
                v += 1.0F / kFactor;
            }
            if (vals.empty() || *vals.rbegin() < maxVoltage - 1e-6F) { vals.insert(maxVoltage); }
            break;
        }
        case QuantTo::Fractions: {
            if (denominator <= 0 || numerator <= 0) {
                vals.insert(minVoltage);
                vals.insert(maxVoltage);
                break;
            }
            float step = resolveFractionStep(settings);
            if (step <= 0.0F) {
                step = static_cast<float>(numerator) / static_cast<float>(denominator);
            }
            float v = std::ceil(minVoltage / step) * step;
            if (v > minVoltage + 1e-6F) { vals.insert(minVoltage); }
            while (v <= maxVoltage + 1e-6F) {
                if (v >= minVoltage) { vals.insert(v); }
                v += step;
            }
            if (vals.empty() || *vals.rbegin() < maxVoltage - 1e-6F) { vals.insert(maxVoltage); }
            break;
        }
    }

    StepNudgeTable table;
    table.values.assign(vals.begin(), vals.end());
    if (table.values.size() > 1) {
        table.averageStep = (table.values.back() - table.values.front()) /
                            static_cast<float>(table.values.size() - 1);
    }
    return table;
}

float nudgeStepValue(const StepNudgeTable& table, float current, int direction)
{
    if (table.values.empty()) { return current; }
    if (table.values.size() == 1) { return table.values[0]; }

    const auto it = std::lower_bound(table.values.begin(), table.values.end(), current);

    size_t idx = 0;
    if (it == table.values.end()) { idx = table.values.size() - 1; }
    else if (it == table.values.begin()) {
        idx = 0;
    }
    else {
        const auto prev = std::prev(it);
        if (std::abs(current - *prev) <= std::abs(current - *it)) {
            idx = static_cast<size_t>(std::distance(table.values.begin(), prev));
        }
        else {
            idx = static_cast<size_t>(std::distance(table.values.begin(), it));
        }
    }

    if (direction > 0 && idx < table.values.size() - 1) { idx++; }
    else if (direction < 0 && idx > 0) {
        idx--;
    }

    return table.values[idx];
}

}  // namespace arr
