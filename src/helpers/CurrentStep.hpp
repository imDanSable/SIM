#pragma once

#include <rack.hpp>

#include <algorithm>
#include <atomic>
#include <cstdint>

struct CurrentStep {
    enum class CurrentStepMapping : std::uint8_t {
        FixedOverRange = 0,
        InclusiveOverLength = 1,
        FractionOfLength = 2,
    };

    [[nodiscard]] static constexpr float currentStepVoltage(CurrentStepMapping mapping,
                                                            int step,
                                                            int length,
                                                            int range) noexcept
    {
        if (length <= 0) { return 0.0F; }
        switch (mapping) {
            case CurrentStepMapping::InclusiveOverLength:
                return length == 1
                           ? 0.0F
                           : 10.0F * static_cast<float>(step) / static_cast<float>(length - 1);
            case CurrentStepMapping::FractionOfLength:
                return 10.0F * static_cast<float>(step) / static_cast<float>(length);
            case CurrentStepMapping::FixedOverRange:
            default:
                return 10.0F * static_cast<float>(step) /
                       static_cast<float>(std::max(range, length));
        }
    }

    [[nodiscard]] CurrentStepMapping currentStepMapping() const noexcept
    { return currentStepMapping_.load(std::memory_order_relaxed); }
    void setCurrentStepMapping(CurrentStepMapping mapping) noexcept
    {
        if (mapping != CurrentStepMapping::InclusiveOverLength &&
            mapping != CurrentStepMapping::FractionOfLength) {
            mapping = CurrentStepMapping::FixedOverRange;
        }
        currentStepMapping_.store(mapping, std::memory_order_relaxed);
    }

   protected:
    static constexpr const char* kCurrentStepKey = "currentStepMapping";

    void saveCurrentStep(json_t* root) const
    {
        json_object_set_new(root, kCurrentStepKey,
                            json_integer(static_cast<int>(currentStepMapping())));
    }
    void loadCurrentStep(const json_t* value) noexcept
    {
        const json_int_t raw = json_is_integer(value) ? json_integer_value(value) : 0;
        setCurrentStepMapping(static_cast<CurrentStepMapping>(std::clamp<json_int_t>(raw, 0, 3)));
    }

   private:
    std::atomic<CurrentStepMapping> currentStepMapping_{CurrentStepMapping::FixedOverRange};
};
