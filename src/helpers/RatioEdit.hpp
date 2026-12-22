#pragma once

#include <cmath>
#include <cstdint>
#include <memory>
#include <rack.hpp>
#include <string>

#include "CvIndicator.hpp"

namespace helper {

[[nodiscard]] inline bool ratioScrolls(const rack::engine::Module* module,
                                       bool knobScroll,
                                       float delta) noexcept
{ return module != nullptr && knobScroll && delta != 0.0F; }

[[nodiscard]] inline int ratioParamAt(float x,
                                      float width,
                                      int numeratorParamId,
                                      int denominatorParamId) noexcept
{ return x < width * 0.5F ? numeratorParamId : denominatorParamId; }

[[nodiscard]] inline float ratioNotch(float value, float delta) noexcept
{ return value + (delta > 0.0F ? 1.0F : -1.0F); }

inline std::unique_ptr<rack::history::ParamChange> setRatio(rack::engine::Module& module,
                                                            int paramId,
                                                            float value)
{
    auto* quantity = module.getParamQuantity(paramId);
    const float oldValue = quantity->getValue();
    quantity->setValue(value);
    const float newValue = quantity->getValue();
    if (newValue == oldValue) { return nullptr; }
    auto step = std::make_unique<rack::history::ParamChange>();
    step->name = "change ratio";
    step->moduleId = module.id;
    step->paramId = paramId;
    step->oldValue = oldValue;
    step->newValue = newValue;
    return step;
}

struct RatioCv {
    float setting;
    float low;
    float high;
    float volts;

    [[nodiscard]] float sum() const noexcept
    { return addCv(setting, volts, low, high); }
    [[nodiscard]] int value() const noexcept
    { return static_cast<int>(std::lround(sum())); }
};

[[nodiscard]] inline RatioCv ratioCv(rack::engine::Module& module,
                                     int param,
                                     int input,
                                     int channel)
{
    const auto& quantity = *module.paramQuantities[static_cast<std::size_t>(param)];
    auto& port = module.inputs[static_cast<std::size_t>(input)];
    return {module.params[static_cast<std::size_t>(param)].getValue(), quantity.minValue,
            quantity.maxValue, port.getNormalPolyVoltage(0.0F, static_cast<std::uint8_t>(channel))};
}

[[nodiscard]] inline std::string ratioChoice(bool numerator,
                                             int value,
                                             int numeratorSetting,
                                             int denominatorSetting)
{
    return std::to_string(numerator ? value : numeratorSetting) + "/" +
           std::to_string(numerator ? denominatorSetting : value);
}

inline int ratioRange(const rack::engine::ParamQuantity& quantity)
{ return static_cast<int>(std::lround(quantity.maxValue - quantity.minValue)) + 1; }

inline void setRatioRange(rack::engine::ParamQuantity& quantity, int size)
{
    quantity.maxValue = quantity.minValue + static_cast<float>(size - 1);
    quantity.setImmediateValue(quantity.getImmediateValue());
}

}  // namespace helper
