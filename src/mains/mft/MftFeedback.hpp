#pragma once

#include <array>
#include <cstdint>
#include <optional>

class MftAssignment;

class MftFeedback {
   public:
    void forgetRing(bool shifted)
    { assumedRingCc_[shifted].reset(); }

    bool quiet() const
    { return quietRemaining_ > 0.0; }
    std::optional<uint8_t> readRing(const MftAssignment& target, bool shifted);
    void startQuiet();
    void elapse(float sampleTime);
    void turn(uint8_t cc, const MftAssignment& target, bool shifted);

   private:
    double quietRemaining_ = 0.0;
    std::array<std::optional<uint8_t>, 2> assumedRingCc_;
};
