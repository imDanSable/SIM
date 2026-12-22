#pragma once
#include <span>

namespace helpers::quantize {
enum class Direction { Closest, Down, Up };

class SelectionQuantizer {
   public:
    SelectionQuantizer() = default;
    SelectionQuantizer(std::span<const float> selections, Direction direction)
    { configure(selections, direction); }

    void configure(std::span<const float> selections, Direction direction);
    float restrict(float value) const;
    float octaveFold(float value) const;

   private:
    const float* selections_ = nullptr;
    int count_ = 0;
    Direction direction_ = Direction::Closest;
};

float restrictToSelections(float value, const float* selections, int count, Direction direction);
float octaveFoldToSelections(float value, const float* selections, int count, Direction direction);

void quantizeSelectionBuffer(std::span<const float> input,
                             std::span<float> output,
                             std::span<const float> selections,
                             Direction direction,
                             bool octaveFold);
}  // namespace helpers::quantize
