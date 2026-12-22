#pragma once

namespace helper {

class RelativeStepAccumulator {
   public:
    [[nodiscard]] int add(float motionDelta, float stepSize)
    {
        residual_ += motionDelta;
        if (!(stepSize > 0.0F)) { return 0; }

        int steps = 0;
        while (residual_ >= stepSize) {
            ++steps;
            residual_ -= stepSize;
        }
        while (residual_ <= -stepSize) {
            --steps;
            residual_ += stepSize;
        }
        return steps;
    }

    void clear()
    { residual_ = 0.0F; }

    [[nodiscard]] float residual() const
    { return residual_; }

   private:
    float residual_ = 0.0F;
};

}  // namespace helper
