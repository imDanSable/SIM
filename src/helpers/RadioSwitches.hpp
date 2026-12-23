#pragma once

#include "../plugin.hpp"

namespace helper {

class RadioSwitches final {
   public:
    RadioSwitches(rack::engine::Module& module, int first, int count) noexcept
        : module_(module), first_(first), count_(count)
    {
    }

    static void configure(rack::engine::ParamQuantity& quantity)
    {
        quantity.snapEnabled = false;
        quantity.resetEnabled = false;
        quantity.randomizeEnabled = false;
    }

    void show(int picked)
    {
        for (int i = 0; i < count_; ++i)
            module_.params[first_ + i].setValue(i == picked ? 1.0F : 0.0F);
        shown_ = picked;
    }

    template <class Press>
    [[nodiscard]] bool samplePresses(int picked, Press&& press)
    {
        unsigned down = 0;
        bool stale = false;
        for (int i = 0; i < count_; ++i) {
            const float value = module_.params[first_ + i].getValue();
            stale |= value != (i == picked ? 1.0F : 0.0F);
            if (value <= 0.5F) { continue; }
            down |= 1U << i;
            if (i != picked && i != shown_ && (held_ & (1U << i)) == 0) { press(i); }
        }
        held_ = down;
        return stale;
    }

   private:
    rack::engine::Module& module_;
    int first_;
    int count_;
    unsigned held_ = 0;
    int shown_ = -1;
};

}  // namespace helper
