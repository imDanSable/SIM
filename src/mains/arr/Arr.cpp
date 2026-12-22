#include "Arr.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <tuple>
#include <utility>

using namespace rack;

namespace {
constexpr int kKnobCount = 16;

int clampRootNote(int note)
{ return math::clamp(note, 0, 11); }

int clampNumerator(int value)
{ return math::clamp(value, 1, static_cast<int>(arr::kMaxNumerator)); }

int clampDenominator(int value)
{ return math::clamp(value, 1, static_cast<int>(arr::kMaxDenominator)); }

arr::QuantizeFamily clampFamily(int value)
{
    return static_cast<arr::QuantizeFamily>(
        math::clamp(value, 0, static_cast<int>(arr::QuantizeFamily::RangedFraction)));
}

arr::VoltageMagnitude clampMagnitude(int value)
{
    return static_cast<arr::VoltageMagnitude>(
        math::clamp(value, 0, static_cast<int>(arr::VoltageMagnitude::Ten)));
}

bool isFractionFamily(arr::QuantizeFamily family)
{ return family == arr::QuantizeFamily::Fraction || family == arr::QuantizeFamily::RangedFraction; }

arr::QuantTo clampScaleType(arr::QuantTo type)
{
    if (arr::isScaleQuantTo(type)) { return type; }
    return arr::QuantTo::ChromaticNotes;
}

bool peekModuleParam(json_t* moduleRootJ, int paramId, float& out)
{
    if (moduleRootJ == nullptr || json_is_object(moduleRootJ) == 0) { return false; }
    const json_t* paramsJ = json_object_get(moduleRootJ, "params");
    if (json_is_array(paramsJ) == 0) { return false; }
    if (paramId < 0 || paramId >= static_cast<int>(json_array_size(paramsJ))) { return false; }
    const json_t* entry = json_array_get(paramsJ, static_cast<size_t>(paramId));
    if (json_is_object(entry) != 0) {
        const json_t* valueJ = json_object_get(entry, "value");
        if (json_is_number(valueJ) == 0) { return false; }
        out = static_cast<float>(json_number_value(valueJ));
        return true;
    }
    if (json_is_number(entry) != 0) {
        out = static_cast<float>(json_number_value(entry));
        return true;
    }
    return false;
}
}  // namespace

Arr::Arr()
    : Main(kNodeIdentity), observation_(*this, PARAM_KNOB, PARAM_QUANTIZE_FAMILY, OUTPUT_MAIN)
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    for (int i = 0; i < kKnobCount; ++i) {
        configParam<ArrParamQuantity>(PARAM_KNOB + i, 0.0F, 10.0F, 0.0F, "", "V");
    }
    configSwitch(PARAM_QUANTIZE_FAMILY, 0.0F, 3.0F, 0.0F, "Quantize family",
                 {"Off", "Scale", "Fraction", "Ranged fraction"});
    configSwitch(PARAM_SNAP_TO_QUANT, 0.0F, 1.0F, 0.0F, "Snap to quantized values", {"Off", "On"});
    configSwitch(PARAM_VOLTAGE_MAGNITUDE, 0.0F, 4.0F,
                 static_cast<float>(arr::VoltageMagnitude::Ten), "Voltage range",
                 {"1V", "2V", "3V", "5V", "10V"});
    configSwitch(PARAM_BIPOLAR, 0.0F, 1.0F, 0.0F, "Bipolar", {"Off", "On"});
    getParamQuantity(PARAM_QUANTIZE_FAMILY)->randomizeEnabled = false;
    getParamQuantity(PARAM_SNAP_TO_QUANT)->randomizeEnabled = false;
    getParamQuantity(PARAM_VOLTAGE_MAGNITUDE)->randomizeEnabled = false;
    getParamQuantity(PARAM_BIPOLAR)->randomizeEnabled = false;
    configOutput(OUTPUT_MAIN, "Main");
    quantizerWord_ = arr::packQuantizerControls(quantizerControls());
}

void Arr::onPortChange(const PortChangeEvent& event)
{
    observation_.onPortChange(event);
    noteStructureChange();
}

void Arr::onReset(const ResetEvent& e)
{
    Main::onReset(e);
    observedFamily_ = getQuantizeFamily();
    syncVoltageBoundsFromParams();
    applyParamQuantityBounds();
    quantizeAll();
}

void Arr::onRandomize(const RandomizeEvent& e)
{
    Main::onRandomize(e);
    quantizeAll();
}

json_t* Arr::dataToJson()
{
    json_t* root = json_object();
    json_object_set_new(root, "scaleType", json_integer(static_cast<int>(scaleType_)));
    json_object_set_new(root, "rootNote", json_integer(rootNote_));
    json_object_set_new(root, "numerator", json_integer(numerator_));
    json_object_set_new(root, "denominator", json_integer(denominator_));
    json_object_set_new(root, "roundingDirection", json_integer(0));
    return root;
}

void Arr::prepareKnobBoundsForParamRestore(json_t* moduleRootJ)
{
    float minV = -10.0F;
    float maxV = 10.0F;
    bool haveBounds = false;

    if (moduleRootJ != nullptr && json_is_object(moduleRootJ) != 0) {
        if (const json_t* dataJ = json_object_get(moduleRootJ, "data"); json_is_object(dataJ)) {
            if (const json_t* rangeJ = json_object_get(dataJ, "voltageRange");
                json_is_integer(rangeJ)) {
                arr::VoltageMagnitude magnitude = arr::VoltageMagnitude::Ten;
                bool bipolar = false;
                if (arr::migrateLegacyVoltageRange(static_cast<int>(json_integer_value(rangeJ)),
                                                   magnitude, bipolar)) {
                    const auto bounds = arr::voltageBounds(magnitude, bipolar);
                    minV = bounds.first;
                    maxV = bounds.second;
                    haveBounds = true;
                }
            }
        }
        if (!haveBounds) {
            float magRaw = static_cast<float>(arr::VoltageMagnitude::Ten);
            float bipRaw = 0.0F;
            const bool haveMag = peekModuleParam(moduleRootJ, PARAM_VOLTAGE_MAGNITUDE, magRaw);
            const bool haveBip = peekModuleParam(moduleRootJ, PARAM_BIPOLAR, bipRaw);
            if (haveMag || haveBip) {
                const auto magnitude = clampMagnitude(static_cast<int>(std::lround(magRaw)));
                const bool bipolar = bipRaw > 0.5F;
                const auto bounds = arr::voltageBounds(magnitude, bipolar);
                minV = bounds.first;
                maxV = bounds.second;
            }
        }
    }
    for (int i = 0; i < kKnobCount; ++i) {
        if (ParamQuantity* pq = getParamQuantity(PARAM_KNOB + i)) {
            pq->minValue = minV;
            pq->maxValue = maxV;
        }
    }
}

void Arr::fromJson(json_t* rootJ)
{
    prepareKnobBoundsForParamRestore(rootJ);
    Main::fromJson(rootJ);
}

void Arr::writeQuantizeFamilyParam(arr::QuantizeFamily family)
{
    params[PARAM_QUANTIZE_FAMILY].setValue(static_cast<float>(family));
    observedFamily_ = family;
}

void Arr::applyLegacyQuantTo(arr::QuantTo mode)
{
    switch (mode) {
        case arr::QuantTo::None: writeQuantizeFamilyParam(arr::QuantizeFamily::Off); break;
        case arr::QuantTo::ChromaticNotes:
        case arr::QuantTo::MinorScale:
        case arr::QuantTo::MajorScale:
        case arr::QuantTo::MinorPentatonic:
        case arr::QuantTo::MajorPentatonic:
        case arr::QuantTo::BluesMinor:
        case arr::QuantTo::Dorian:
        case arr::QuantTo::Mixolydian:
        case arr::QuantTo::HarmonicMinor:
        case arr::QuantTo::Phrygian:
        case arr::QuantTo::Lydian:
            writeQuantizeFamilyParam(arr::QuantizeFamily::Scale);
            scaleType_ = mode;
            break;
        case arr::QuantTo::WholeVolts:
            writeQuantizeFamilyParam(arr::QuantizeFamily::Fraction);
            numerator_ = 1;
            denominator_ = 1;
            break;
        case arr::QuantTo::TenSixteenth:
            writeQuantizeFamilyParam(arr::QuantizeFamily::Fraction);
            numerator_ = 10;
            denominator_ = 16;
            break;
        case arr::QuantTo::Fractions:
            writeQuantizeFamilyParam(arr::QuantizeFamily::Fraction);
            break;
    }
}

void Arr::dataFromJson(json_t* rootJ)
{
    if (!rootJ || json_is_object(rootJ) == 0) { return; }

    int quantCandidate = 0;
    bool haveLegacyQuant = false;
    if (const json_t* snapToJ = json_object_get(rootJ, "snapTo"); json_is_integer(snapToJ)) {
        quantCandidate = static_cast<int>(json_integer_value(snapToJ));
        haveLegacyQuant = true;
    }
    if (const json_t* quantToJ = json_object_get(rootJ, "quantTo"); json_is_integer(quantToJ)) {
        quantCandidate = static_cast<int>(json_integer_value(quantToJ));
        haveLegacyQuant = true;
    }

    int voltageRangeCandidate = 0;
    bool haveLegacyVoltageRange = false;
    int rootNote = rootNote_;
    int numerator = numerator_;
    int denominator = denominator_;
    int scaleTypeCandidate = static_cast<int>(scaleType_);
    bool haveScaleType = false;
    bool snapToQuant = getSnapToQuant();
    bool haveSnapToQuant = false;

    if (const json_t* j = json_object_get(rootJ, "voltageRange"); json_is_integer(j)) {
        voltageRangeCandidate = static_cast<int>(json_integer_value(j));
        haveLegacyVoltageRange = true;
    }
    if (const json_t* j = json_object_get(rootJ, "rootNote"); json_is_integer(j)) {
        rootNote = static_cast<int>(json_integer_value(j));
    }
    if (const json_t* j = json_object_get(rootJ, "numerator"); json_is_integer(j)) {
        numerator = static_cast<int>(json_integer_value(j));
    }
    if (const json_t* j = json_object_get(rootJ, "denominator"); json_is_integer(j)) {
        denominator = static_cast<int>(json_integer_value(j));
    }
    if (const json_t* j = json_object_get(rootJ, "scaleType"); json_is_integer(j)) {
        scaleTypeCandidate = static_cast<int>(json_integer_value(j));
        haveScaleType = true;
    }
    if (const json_t* j = json_object_get(rootJ, "snapToQuant"); j != nullptr) {
        if (json_is_integer(j)) {
            snapToQuant = json_integer_value(j) != 0;
            haveSnapToQuant = true;
        }
        else if (json_is_boolean(j)) {
            snapToQuant = json_is_true(j);
            haveSnapToQuant = true;
        }
    }

    if (haveLegacyVoltageRange) {
        arr::VoltageMagnitude magnitude = arr::VoltageMagnitude::Ten;
        bool bipolar = false;
        if (arr::migrateLegacyVoltageRange(voltageRangeCandidate, magnitude, bipolar)) {
            writeVoltageParams(magnitude, bipolar);
        }
    }
    syncVoltageBoundsFromParams();

    rootNote_ = clampRootNote(rootNote);
    numerator_ = clampNumerator(numerator);
    denominator_ = clampDenominator(denominator);
    if (haveSnapToQuant) { setSnapToQuant(snapToQuant); }

    if (haveScaleType && arr::isScaleQuantTo(static_cast<arr::QuantTo>(scaleTypeCandidate))) {
        scaleType_ = static_cast<arr::QuantTo>(scaleTypeCandidate);
    }

    constexpr std::array<arr::QuantTo, 7> kLegacyQuantTo{{
        arr::QuantTo::None,
        arr::QuantTo::ChromaticNotes,
        arr::QuantTo::MinorScale,
        arr::QuantTo::MajorScale,
        arr::QuantTo::WholeVolts,
        arr::QuantTo::TenSixteenth,
        arr::QuantTo::Fractions,
    }};
    if (haveLegacyQuant && quantCandidate >= 0 &&
        quantCandidate < static_cast<int>(kLegacyQuantTo.size())) {
        applyLegacyQuantTo(kLegacyQuantTo[quantCandidate]);
    }
    observedFamily_ = getQuantizeFamily();

    applyParamQuantityBounds();

    for (int i = 0; i < kKnobCount; ++i) {
        char key[16];
        std::snprintf(key, sizeof(key), "knob%d", i);
        if (const json_t* j = json_object_get(rootJ, key); json_is_number(j)) {
            const float raw = static_cast<float>(json_number_value(j));
            const float clamped = math::clamp(raw, minVoltage_, maxVoltage_);
            params[PARAM_KNOB + i].setValue(clamped);
        }
    }
    markQuantizerDirty();
}

arr::QuantizeFamily Arr::getQuantizeFamily() const
{
    const int raw = static_cast<int>(std::lround(params[PARAM_QUANTIZE_FAMILY].value));
    return clampFamily(raw);
}

void Arr::setQuantizeFamily(arr::QuantizeFamily family)
{
    const auto clamped = clampFamily(static_cast<int>(family));
    writeQuantizeFamilyParam(clamped);
    observedFamily_ = clamped;
    quantizeAll();
}

Arr::SwitchExactState Arr::captureSwitchState() const
{
    SwitchExactState state{};
    state.family = getQuantizeFamily();
    state.magnitude = getVoltageMagnitude();
    state.bipolar = getBipolar();
    for (int i = 0; i < kKnobCount; ++i) {
        state.knobs[static_cast<std::size_t>(i)] = params[PARAM_KNOB + i].value;
    }
    return state;
}

void Arr::restoreSwitchState(const SwitchExactState& state)
{
    writeVoltageParams(state.magnitude, state.bipolar);
    syncVoltageBoundsFromParams();
    applyParamQuantityBounds();
    const auto clamped = clampFamily(static_cast<int>(state.family));
    writeQuantizeFamilyParam(clamped);
    observedFamily_ = clamped;
    for (int i = 0; i < kKnobCount; ++i) {
        const float value = state.knobs[static_cast<std::size_t>(i)];
        params[PARAM_KNOB + i].setValue(value);
    }
    markQuantizerDirty();
}

Arr::ScaleSettingsExactState Arr::captureScaleSettingsState() const
{
    ScaleSettingsExactState state{};
    state.scaleType = scaleType_;
    state.rootNote = rootNote_;
    for (int i = 0; i < kKnobCount; ++i) {
        state.knobs[static_cast<std::size_t>(i)] = params[PARAM_KNOB + i].value;
    }
    return state;
}

void Arr::restoreScaleSettingsState(const ScaleSettingsExactState& state)
{
    scaleType_ = clampScaleType(state.scaleType);
    rootNote_ = clampRootNote(state.rootNote);
    for (int i = 0; i < kKnobCount; ++i) {
        const float value = state.knobs[static_cast<std::size_t>(i)];
        params[PARAM_KNOB + i].setValue(value);
    }
    markQuantizerDirty();
}

Arr::FractionSettingsExactState Arr::captureFractionSettingsState() const
{
    FractionSettingsExactState state{};
    state.numerator = numerator_;
    state.denominator = denominator_;
    for (int i = 0; i < kKnobCount; ++i) {
        state.knobs[static_cast<std::size_t>(i)] = params[PARAM_KNOB + i].value;
    }
    return state;
}

void Arr::restoreFractionSettingsState(const FractionSettingsExactState& state)
{
    numerator_ = clampNumerator(state.numerator);
    denominator_ = clampDenominator(state.denominator);
    for (int i = 0; i < kKnobCount; ++i) {
        const float value = state.knobs[static_cast<std::size_t>(i)];
        params[PARAM_KNOB + i].setValue(value);
    }
    markQuantizerDirty();
}

arr::QuantTo Arr::getScaleType() const
{ return scaleType_; }

void Arr::setScaleType(arr::QuantTo type)
{
    scaleType_ = clampScaleType(type);
    if (getQuantizeFamily() == arr::QuantizeFamily::Scale) { quantizeAll(); }
    markQuantizerDirty();
}

arr::QuantizerControls Arr::quantizerControls() const
{
    return {.scaleType = scaleType_,
            .rootNote = rootNote_,
            .numerator = numerator_,
            .denominator = denominator_,
            .magnitude = getVoltageMagnitude(),
            .bipolar = getBipolar()};
}

arr::QuantizeSettings Arr::makeQuantizeSettings() const
{ return makeQuantizeSettings(static_cast<int>(getQuantizeFamily()), quantizerControls()); }

arr::QuantizeSettings Arr::makeQuantizeSettings(int familyPosition,
                                                const arr::QuantizerControls& controls)
{
    arr::QuantizeSettings settings{};
    const auto family = clampFamily(familyPosition);
    switch (family) {
        case arr::QuantizeFamily::Off:
            settings.mode = arr::QuantTo::None;
            settings.fractionRelative = false;
            break;
        case arr::QuantizeFamily::Scale:
            settings.mode = controls.scaleType;
            settings.fractionRelative = false;
            break;
        case arr::QuantizeFamily::Fraction:
            settings.mode = arr::QuantTo::Fractions;
            settings.fractionRelative = false;
            break;
        case arr::QuantizeFamily::RangedFraction:
            settings.mode = arr::QuantTo::Fractions;
            settings.fractionRelative = true;
            break;
    }
    settings.rootNote = controls.rootNote;
    settings.numerator = controls.numerator;
    settings.denominator = controls.denominator;
    std::tie(settings.minVoltage, settings.maxVoltage) =
        arr::voltageBounds(controls.magnitude, controls.bipolar);
    return settings;
}

arr::FormatKind Arr::formatKind() const
{
    switch (getQuantizeFamily()) {
        case arr::QuantizeFamily::Off: return arr::FormatKind::RawVolts;
        case arr::QuantizeFamily::Scale: return arr::FormatKind::Spn;
        case arr::QuantizeFamily::Fraction:
        case arr::QuantizeFamily::RangedFraction: return arr::FormatKind::Fractions;
    }
    return arr::FormatKind::RawVolts;
}

void Arr::markQuantizerDirty()
{
    quantStepsDirty_ = true;
    quantizerWord_ = arr::packQuantizerControls(quantizerControls());
}

float Arr::quantizeValue(float value) const
{ return arr::quantizeValue(value, makeQuantizeSettings()); }

void Arr::quantizeAll()
{
    quantizerRuntime_.configure(makeQuantizeSettings());
    for (int i = 0; i < kKnobCount; ++i) {
        const float clamped =
            math::clamp(params[PARAM_KNOB + i].getValue(), minVoltage_, maxVoltage_);
        params[PARAM_KNOB + i].setValue(quantizerRuntime_.quantize(clamped));
    }
    markQuantizerDirty();
}

void Arr::applyParamQuantityBounds()
{
    for (int i = 0; i < kKnobCount; ++i) {
        if (ParamQuantity* pq = getParamQuantity(PARAM_KNOB + i)) {
            pq->minValue = minVoltage_;
            pq->maxValue = maxVoltage_;
        }
    }
}

void Arr::writeVoltageParams(arr::VoltageMagnitude magnitude, bool bipolar)
{
    params[PARAM_VOLTAGE_MAGNITUDE].setValue(
        static_cast<float>(clampMagnitude(static_cast<int>(magnitude))));
    params[PARAM_BIPOLAR].setValue(bipolar ? 1.0F : 0.0F);
}

void Arr::syncVoltageBoundsFromParams()
{
    const auto bounds = arr::voltageBounds(getVoltageMagnitude(), getBipolar());
    minVoltage_ = bounds.first;
    maxVoltage_ = bounds.second;
}

void Arr::applyVoltageSpan(arr::VoltageMagnitude magnitude, bool bipolar, bool rescaleKnobs)
{
    const float prevMagnitude = maxVoltage_;
    writeVoltageParams(magnitude, bipolar);
    syncVoltageBoundsFromParams();

    if (rescaleKnobs) {
        for (int i = 0; i < kKnobCount; ++i) {
            params[PARAM_KNOB + i].setValue(voltage::carry(
                params[PARAM_KNOB + i].getValue(), prevMagnitude, {minVoltage_, maxVoltage_}));
        }
    }
    applyParamQuantityBounds();
    if (rescaleKnobs) { quantizeAll(); }
    else {
        markQuantizerDirty();
    }
}

int Arr::getRootNote() const
{ return rootNote_; }

void Arr::setRootNote(int note)
{
    rootNote_ = clampRootNote(note);
    quantizeAll();
}

arr::VoltageMagnitude Arr::getVoltageMagnitude() const
{
    const int raw = static_cast<int>(std::lround(params[PARAM_VOLTAGE_MAGNITUDE].value));
    return clampMagnitude(raw);
}

bool Arr::getBipolar() const
{ return params[PARAM_BIPOLAR].value > 0.5F; }

void Arr::setVoltageSpan(arr::VoltageMagnitude magnitude, bool bipolar)
{ applyVoltageSpan(clampMagnitude(static_cast<int>(magnitude)), bipolar, true); }

void Arr::adoptSwitchParams()
{
    const auto magnitude = getVoltageMagnitude();
    const bool bipolar = getBipolar();
    if (arr::voltageBounds(magnitude, bipolar) != std::pair(minVoltage_, maxVoltage_)) {
        setVoltageSpan(magnitude, bipolar);
    }
    const auto family = getQuantizeFamily();
    if (family != observedFamily_) { setQuantizeFamily(family); }
}

int Arr::getNumerator() const
{ return numerator_; }

void Arr::setNumerator(int value)
{
    numerator_ = clampNumerator(value);
    if (isFractionFamily(getQuantizeFamily())) { quantizeAll(); }
    markQuantizerDirty();
}

int Arr::getDenominator() const
{ return denominator_; }

void Arr::setDenominator(int value)
{
    denominator_ = clampDenominator(value);
    if (isFractionFamily(getQuantizeFamily())) { quantizeAll(); }
    markQuantizerDirty();
}

bool Arr::getSnapToQuant() const
{ return params[PARAM_SNAP_TO_QUANT].value > 0.5F; }

void Arr::setSnapToQuant(bool enabled)
{ params[PARAM_SNAP_TO_QUANT].setValue(enabled ? 1.0F : 0.0F); }

float Arr::nudgeStepValue(float current, int direction)
{
    if (quantStepsDirty_) {
        stepNudgeTable_ = arr::buildStepNudgeTable(makeQuantizeSettings());
        quantStepsDirty_ = false;
    }
    return arr::nudgeStepValue(stepNudgeTable_, current, direction);
}

float Arr::averageNudgeStep()
{
    if (quantStepsDirty_) {
        stepNudgeTable_ = arr::buildStepNudgeTable(makeQuantizeSettings());
        quantStepsDirty_ = false;
    }
    return stepNudgeTable_.averageStep;
}

void Arr::ArrParamQuantity::setValue(float value)
{
    auto* const moduleArr = static_cast<Arr*>(module);
    if (moduleArr == nullptr) { return; }
    value = math::clampSafe(value, getMinValue(), getMaxValue());
    if (moduleArr->getSnapToQuant()) { value = moduleArr->quantizeValue(value); }
    moduleArr->params[paramId].setValue(value);
}

std::string Arr::ArrParamQuantity::getDisplayValueString()
{
    const auto* const moduleArr = static_cast<const Arr*>(module);
    if (moduleArr == nullptr) { return {}; }
    const float value = moduleArr->params[paramId].value;
    return arr::formatValue(value, moduleArr->makeQuantizeSettings(), moduleArr->formatKind());
}

void Arr::ArrParamQuantity::setDisplayValueString(std::string s)
{
    auto* const moduleArr = static_cast<Arr*>(module);
    if (moduleArr == nullptr) { return; }

    const auto settings = moduleArr->makeQuantizeSettings();
    const auto kind = moduleArr->formatKind();
    const auto parsed = arr::parseValue(s, settings, kind);
    if (parsed.ok) {
        moduleArr->params[paramId].setValue(parsed.value);
        return;
    }

    try {
        const float parsedFallback = std::stof(s);
        moduleArr->params[paramId].setValue(moduleArr->quantizeValue(
            math::clampSafe(parsedFallback, getMinValue(), getMaxValue())));
    }
    catch (...) {
    }
}

std::string Arr::ArrParamQuantity::getString()
{
    const auto* const moduleArr = static_cast<const Arr*>(module);
    if (moduleArr == nullptr) { return {}; }

    const auto settings = moduleArr->makeQuantizeSettings();
    const auto kind = moduleArr->formatKind();
    const float value = moduleArr->params[paramId].value;
    std::string formatted = arr::formatValue(value, settings, kind);

    switch (kind) {
        case arr::FormatKind::RawVolts: return getLabel() + ": " + formatted + "V";
        case arr::FormatKind::Fractions: return getLabel() + ": " + formatted;
        case arr::FormatKind::Spn: return formatted;
    }
    return formatted;
}
