#pragma once

namespace chain_ui {

inline constexpr int kDefaultStepCount = 16;
inline constexpr int kMaxStepCount = 64;

[[nodiscard]] constexpr int validStepCount(long long count) noexcept
{
    const bool valid =
        count >= kDefaultStepCount && count <= kMaxStepCount && count % kDefaultStepCount == 0;
    return valid ? static_cast<int>(count) : kDefaultStepCount;
}

struct StepCountWidget {
    [[nodiscard]] virtual int addressableStepCount() const = 0;

   protected:
    ~StepCountWidget() = default;
};

[[nodiscard]] inline int memberStepCount(const StepCountWidget* source)
{ return source != nullptr ? source->addressableStepCount() : kDefaultStepCount; }

}  // namespace chain_ui
