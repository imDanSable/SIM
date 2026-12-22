#pragma once

#include <array>
#include <atomic>

namespace helper {

template <typename T>
class Latest {
    static_assert(std::atomic<unsigned>::is_always_lock_free);

   public:
    void publish(const T& value) noexcept
    {
        slots_[back_] = value;
        back_ = middle_.exchange(back_ | kFresh, std::memory_order_acq_rel) & kSlot;
    }

    bool take() noexcept
    {
        if ((middle_.load(std::memory_order_relaxed) & kFresh) == 0U) { return false; }
        front_ = middle_.exchange(front_, std::memory_order_acq_rel) & kSlot;
        return true;
    }

    [[nodiscard]] const T& value() const noexcept
    { return slots_[front_]; }

   private:
    static constexpr unsigned kSlot = 3U;
    static constexpr unsigned kFresh = 4U;

    std::array<T, 3> slots_{};
    std::atomic<unsigned> middle_{1U};
    unsigned back_ = 0U;
    unsigned front_ = 2U;
};

}  // namespace helper
