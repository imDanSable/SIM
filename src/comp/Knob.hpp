#pragma once

#include "../theme/ThemedKnobBase.hpp"

namespace comp {

struct Knob : ThemedKnobBase {
    Knob() : ThemedKnobBase("SIMKnob.svg", "SIMKnob-bg.svg")
    { cvArcSize = {9.16667F, 2.5F}; }
};

struct SingleKnob : ThemedKnobBase {
    SingleKnob() : ThemedKnobBase("SIMSingleKnob.svg", "SIMSingleKnob-bg.svg")
    { cvArcSize = {7.745F, 1.0F}; }
};

}  // namespace comp
