#pragma once

#include "../plugin.hpp"

#include <cmath>
#include <cstdio>
#include <string>

struct DurationQuantity : rack::engine::ParamQuantity {
    [[nodiscard]] virtual bool usesMilliseconds() const noexcept = 0;

    [[nodiscard]] float displayScale() const noexcept
    { return usesMilliseconds() ? 1000.0F : 100.0F; }

    float getDisplayValue() override
    { return getValue() * displayScale(); }

    void setDisplayValue(float displayValue) override
    {
        if (std::isnan(displayValue)) { return; }
        setImmediateValue(displayValue / displayScale());
    }

    std::string getDisplayValueString() override
    {
        const float displayed = getDisplayValue();
        if (std::isnan(displayed)) { return "NaN"; }
        char text[32];
        if (usesMilliseconds()) {
            std::snprintf(text, sizeof text, "%d", static_cast<int>(std::lround(displayed)));
        }
        else {
            std::snprintf(text, sizeof text, "%.1f", static_cast<double>(displayed));
        }
        return text;
    }

    std::string getUnit() override
    { return usesMilliseconds() ? " ms" : "%"; }

    int getDisplayPrecision() override
    { return usesMilliseconds() ? 0 : 1; }
};
