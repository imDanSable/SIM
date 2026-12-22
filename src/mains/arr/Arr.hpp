#pragma once

#include "../../plugin.hpp"
#include "../../topology/Connectable.hpp"
#include "../../topology/SequenceLayout.hpp"
#include "ArrObservation.hpp"
#include "Quantize.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>

struct Arr : Main<Arr> {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::Arr;
    enum ParamId {
        ENUMS(PARAM_KNOB, 16),
        PARAM_QUANTIZE_FAMILY,
        PARAM_SNAP_TO_QUANT,
        PARAM_VOLTAGE_MAGNITUDE,
        PARAM_BIPOLAR,
        PARAMS_LEN
    };
    enum InputId { INPUTS_LEN };
    enum OutputId { OUTPUT_MAIN, OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    struct ArrParamQuantity : rack::ParamQuantity {
        void setValue(float value) override;
        std::string getDisplayValueString() override;
        void setDisplayValueString(std::string s) override;
        std::string getString() override;
    };

    Arr();
    void onPortChange(const PortChangeEvent& event) override;
    void onMembersChange() override
    { observation_.bindChain(layout_); }
    void onReset(const ResetEvent& e) override;
    void onRandomize(const RandomizeEvent& e) override;

    json_t* dataToJson() override;
    void dataFromJson(json_t* rootJ) override;
    void prepareKnobBoundsForParamRestore(json_t* moduleRootJ);
    void fromJson(json_t* rootJ) override;

    arr::QuantizeFamily getQuantizeFamily() const;
    void setQuantizeFamily(arr::QuantizeFamily family);

    struct SwitchExactState {
        arr::QuantizeFamily family = arr::QuantizeFamily::Off;
        arr::VoltageMagnitude magnitude = arr::VoltageMagnitude::Ten;
        bool bipolar = false;
        std::array<float, 16> knobs{};
    };
    SwitchExactState captureSwitchState() const;
    void restoreSwitchState(const SwitchExactState& state);

    struct ScaleSettingsExactState {
        arr::QuantTo scaleType = arr::QuantTo::ChromaticNotes;
        int rootNote = 0;
        std::array<float, 16> knobs{};
    };
    ScaleSettingsExactState captureScaleSettingsState() const;
    void restoreScaleSettingsState(const ScaleSettingsExactState& state);

    struct FractionSettingsExactState {
        int numerator = 1;
        int denominator = 1;
        std::array<float, 16> knobs{};
    };
    FractionSettingsExactState captureFractionSettingsState() const;
    void restoreFractionSettingsState(const FractionSettingsExactState& state);

    arr::QuantTo getScaleType() const;
    void setScaleType(arr::QuantTo type);

    int getRootNote() const;
    void setRootNote(int note);

    int getNumerator() const;
    void setNumerator(int value);
    int getDenominator() const;
    void setDenominator(int value);

    arr::VoltageMagnitude getVoltageMagnitude() const;
    bool getBipolar() const;
    void setVoltageSpan(arr::VoltageMagnitude magnitude, bool bipolar);
    void adoptSwitchParams();

    bool getSnapToQuant() const;
    void setSnapToQuant(bool enabled);

    float quantizeValue(float value) const;
    void quantizeAll();

    float nudgeStepValue(float current, int direction);
    float averageNudgeStep();

    arr::QuantizeSettings makeQuantizeSettings() const;
    arr::FormatKind formatKind() const;

    [[nodiscard]] std::uint16_t displayKnobs() const noexcept
    { return layout_.played; }

   private:
    friend class Main<Arr>;
    void route(const ProcessArgs& args, Notices notices);
    void adoptStructure() noexcept;
    void follow(bool due) noexcept;
    void update(bool due) noexcept;
    void readControls() noexcept;
    int evaluateSequence(bool due, std::span<float, 16> sequence) noexcept;
    void publish(std::span<const float, 16> values, int length) noexcept;
    void markQuantizerDirty();
    arr::QuantizerControls quantizerControls() const;
    static arr::QuantizeSettings makeQuantizeSettings(int familyPosition,
                                                      const arr::QuantizerControls& controls);
    void applyParamQuantityBounds();
    void syncVoltageBoundsFromParams();
    void applyVoltageSpan(arr::VoltageMagnitude magnitude, bool bipolar, bool rescaleKnobs);
    void writeQuantizeFamilyParam(arr::QuantizeFamily family);
    void writeVoltageParams(arr::VoltageMagnitude magnitude, bool bipolar);
    void applyLegacyQuantTo(arr::QuantTo mode);

    arr::QuantTo scaleType_ = arr::QuantTo::ChromaticNotes;
    int rootNote_ = 0;
    int numerator_ = 1;
    int denominator_ = 1;
    float minVoltage_ = 0.0F;
    float maxVoltage_ = 10.0F;
    std::uint32_t quantizerWord_ = 0;

    arr::StepNudgeTable stepNudgeTable_{};
    bool quantStepsDirty_ = true;
    arr::QuantizeRuntime quantizerRuntime_;
    arr::QuantizeRuntime processQuantizer_;
    int processFamily_ = -1;
    std::uint32_t processWord_ = 0;
    arr::QuantizeFamily observedFamily_ = arr::QuantizeFamily::Off;
    std::array<float, 16> knobCache_{};
    ArrObservation observation_;
    SequenceLayout layout_{};
};

extern rack::Model* modelArr;

extern template class Main<Arr>;
