#pragma once

#include "Spike.hpp"

inline void Spike::publishGates(helper::VoiceMask high,
                                int voices,
                                bool gateConnected,
                                bool outDemand) noexcept
{
    if (outDemand) {
        outx_.publish(high.bits());
        high = high.without(outCut_);
    }
    if (gateConnected) { observation_.publishGate(high, std::max(1, voices)); }
}

inline void Spike::progressEoc(float sampleTime) noexcept
{
    for (const int voice : eocHigh_) {
        if (gaitPulses_[static_cast<std::size_t>(voice)].process(sampleTime)) { continue; }
        eocHigh_ = eocHigh_.without(helper::VoiceMask::of(voice));
        observation_.publishGait(GaitX::OUTPUT_EOC, voice, 0.0F);
    }
}
