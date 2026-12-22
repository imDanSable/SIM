#include "SelectionQuantize.hpp"

#include <simd/functions.hpp>

#include <algorithm>
#include <cmath>

namespace helpers::quantize {
namespace {
rack::simd::float_4 restrictToSelectionsSimd(rack::simd::float_4 value,
                                             const float* selections,
                                             int count,
                                             Direction direction)
{
    using float_4 = rack::simd::float_4;

    float_4 closest(NAN);
    float_4 biggest(-1000000.0F);
    float_4 smallest(1000000.0F);
    float_4 minDiff(1000000.0F);

    switch (direction) {
        case Direction::Closest:
            for (int i = 0; i < count; ++i) {
                const float_4 selection(selections[i]);
                const float_4 diff = rack::simd::fabs(value - selection);
                const float_4 better = diff < minDiff;
                closest = rack::simd::ifelse(better, selection, closest);
                minDiff = rack::simd::ifelse(better, diff, minDiff);
            }
            break;
        case Direction::Down:
            for (int i = 0; i < count; ++i) {
                const float_4 selection(selections[i]);
                const float_4 diff = rack::simd::fabs(value - selection);
                smallest = rack::simd::fmin(smallest, selection);
                const float_4 better = (selection <= value) & (diff < minDiff);
                closest = rack::simd::ifelse(better, selection, closest);
                minDiff = rack::simd::ifelse(better, diff, minDiff);
            }
            closest = rack::simd::ifelse(value < smallest, smallest, closest);
            break;
        case Direction::Up:
            for (int i = 0; i < count; ++i) {
                const float_4 selection(selections[i]);
                const float_4 diff = rack::simd::fabs(value - selection);
                biggest = rack::simd::fmax(biggest, selection);
                const float_4 better = (selection >= value) & (diff < minDiff);
                closest = rack::simd::ifelse(better, selection, closest);
                minDiff = rack::simd::ifelse(better, diff, minDiff);
            }
            closest = rack::simd::ifelse(value > biggest, biggest, closest);
            break;
    }

    return closest;
}

rack::simd::float_4 roundingConditionSimd(rack::simd::float_4 diff, Direction direction)
{
    switch (direction) {
        case Direction::Closest: return rack::simd::float_4::mask();
        case Direction::Down: return diff >= 0.0F;
        case Direction::Up: return diff <= 0.0F;
    }
    return rack::simd::float_4::mask();
}

rack::simd::float_4 octaveFoldToSelectionsSimd(rack::simd::float_4 value,
                                               const float* selections,
                                               int count,
                                               Direction direction)
{
    using float_4 = rack::simd::float_4;

    float_4 minDiff(1000000.0F);
    const float firstSelectionFraction = selections[0] - std::floor(selections[0]);
    float_4 closestFraction(std::fabs(firstSelectionFraction));
    float_4 addOctave(0.0F);
    const float_4 inputFloor = rack::simd::floor(value);
    const float_4 inputFraction = value - inputFloor;

    for (int i = 0; i < count; ++i) {
        const float selectionFractionScalar = selections[i] - std::floor(selections[i]);
        const float outputFractionScalar = std::fabs(selectionFractionScalar);
        const float_4 selectionFraction(selectionFractionScalar);
        const float_4 outputFraction(outputFractionScalar);
        const float_4 diff = inputFraction - selectionFraction;
        const float_4 diff2 = inputFraction - (selectionFraction - 1.0F);
        const float_4 diff3 = inputFraction - (selectionFraction + 1.0F);
        const float_4 useDiff = (rack::simd::fabs(diff) < rack::simd::fabs(minDiff)) &
                                roundingConditionSimd(diff, direction);
        closestFraction = rack::simd::ifelse(useDiff, outputFraction, closestFraction);
        minDiff = rack::simd::ifelse(useDiff, diff, minDiff);
        addOctave = rack::simd::ifelse(useDiff, 0.0F, addOctave);

        const float_4 useDiff2 = (rack::simd::fabs(diff2) < rack::simd::fabs(minDiff)) &
                                 roundingConditionSimd(diff2, direction);
        closestFraction = rack::simd::ifelse(useDiff2, outputFraction, closestFraction);
        minDiff = rack::simd::ifelse(useDiff2, diff2, minDiff);
        addOctave = rack::simd::ifelse(useDiff2, -1.0F, addOctave);

        const float_4 useDiff3 = (rack::simd::fabs(diff3) < rack::simd::fabs(minDiff)) &
                                 roundingConditionSimd(diff3, direction);
        closestFraction = rack::simd::ifelse(useDiff3, outputFraction, closestFraction);
        minDiff = rack::simd::ifelse(useDiff3, diff3, minDiff);
        addOctave = rack::simd::ifelse(useDiff3, 1.0F, addOctave);
    }

    return inputFloor + addOctave + closestFraction;
}
}  // namespace
float restrictToSelections(float value, const float* selections, int count, Direction direction)
{
    float closest = NAN;
    float biggest = -1000000.0F;
    float smallest = 1000000.0F;
    float minDiff = 1000000.0F;

    for (int i = 0; i < count; i++) {
        const float selection = selections[i];
        const float diff = std::fabs(value - selection);
        if (direction == Direction::Closest) {
            if (diff < minDiff) {
                closest = selection;
                minDiff = diff;
            }
        }
        else if (direction == Direction::Down) {
            if (selection < smallest) { smallest = selection; }
            if ((selection <= value) && (diff < minDiff)) {
                closest = selection;
                minDiff = diff;
            }
        }
        else if (direction == Direction::Up) {
            if (selection >= biggest) { biggest = selection; }
            if ((selection >= value) && (diff < minDiff)) {
                closest = selection;
                minDiff = diff;
            }
        }
    }

    if ((direction == Direction::Down) && (value < smallest)) { closest = smallest; }
    else if ((direction == Direction::Up) && (value > biggest)) {
        closest = biggest;
    }

    return closest;
}

float octaveFoldToSelections(float value, const float* selections, int count, Direction direction)
{
    auto roundingCondition = [](float diff, Direction direction) -> bool {
        switch (direction) {
            case Direction::Closest: return true;
            case Direction::Down: return (diff >= 0.0F);
            case Direction::Up: return (diff <= 0.0F);
        }
        return false;
    };

    float minDiff = 1000000.0F;
    int closestIdx = 0;
    int addOctave = 0;
    const float inputFraction = value - std::floor(value);

    for (int i = 0; i < count; i++) {
        const float selection = selections[i];
        const float selectionFraction = selection - std::floor(selection);
        const float diff = inputFraction - selectionFraction;
        const float diff2 = inputFraction - (selectionFraction - 1.0F);
        const float diff3 = inputFraction - (selectionFraction + 1.0F);

        if ((std::fabs(diff) < std::fabs(minDiff)) && roundingCondition(diff, direction)) {
            closestIdx = i;
            minDiff = diff;
            addOctave = 0;
        }
        if ((std::fabs(diff2) < std::fabs(minDiff)) && roundingCondition(diff2, direction)) {
            closestIdx = i;
            minDiff = diff2;
            addOctave = -1;
        }
        if ((std::fabs(diff3) < std::fabs(minDiff)) && roundingCondition(diff3, direction)) {
            closestIdx = i;
            minDiff = diff3;
            addOctave = 1;
        }
    }

    return std::floor(value) + static_cast<float>(addOctave) +
           std::fabs(selections[closestIdx] - std::floor(selections[closestIdx]));
}
void SelectionQuantizer::configure(std::span<const float> selections, Direction direction)
{
    selections_ = selections.data();
    count_ = static_cast<int>(selections.size());
    direction_ = direction;
}

float SelectionQuantizer::restrict(float value) const
{
    if (!selections_ || count_ <= 0) { return value; }
    return restrictToSelections(value, selections_, count_, direction_);
}

float SelectionQuantizer::octaveFold(float value) const
{
    if (!selections_ || count_ <= 0) { return value; }
    return octaveFoldToSelections(value, selections_, count_, direction_);
}

void quantizeSelectionBuffer(std::span<const float> input,
                             std::span<float> output,
                             std::span<const float> selections,
                             Direction direction,
                             bool octaveFold)
{
    const size_t count = std::min(input.size(), output.size());
    if (count == 0) { return; }
    if (selections.empty()) {
        std::copy_n(input.begin(), count, output.begin());
        return;
    }
    if (count < 4) {
        const SelectionQuantizer quantizer(selections, direction);
        for (size_t i = 0; i < count; ++i) {
            output[i] = octaveFold ? quantizer.octaveFold(input[i]) : quantizer.restrict(input[i]);
        }
        return;
    }
    const int selectionCount = static_cast<int>(selections.size());
    size_t i = 0;
    for (; i + 3 < count; i += 4) {
        const rack::simd::float_4 inputBlock = rack::simd::float_4::load(input.data() + i);
        rack::simd::float_4 outputBlock =
            octaveFold ? octaveFoldToSelectionsSimd(inputBlock, selections.data(), selectionCount,
                                                    direction)
                       : restrictToSelectionsSimd(inputBlock, selections.data(), selectionCount,
                                                  direction);
        outputBlock.store(output.data() + i);
    }
    if (i < count) {
        const SelectionQuantizer quantizer(selections, direction);
        for (; i < count; ++i) {
            output[i] = octaveFold ? quantizer.octaveFold(input[i]) : quantizer.restrict(input[i]);
        }
    }
}
}  // namespace helpers::quantize
