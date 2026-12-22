#pragma once

#include "GrooverFrame.hpp"

namespace groover {

struct Preview {
    static constexpr int kVoices = 12;
    static constexpr float kStart = 0.35F;
    static constexpr float kLength = 0.75F;
    static constexpr Params kParams{.beats = 11,
                                    .bars = 2,
                                    .tupletDensity = 0.5F,
                                    .ratchetDensity = 0.5F,
                                    .density = 0.6F,
                                    .ceiling = 0.6F,
                                    .tupletRotation = 0.05F,
                                    .ratchetRotation = 0.25F,
                                    .baseVelocity = 9.0F,
                                    .velocityDepth = 0.75F,
                                    .duration = 0.8F,
                                    .durationSpread = 0.3F,
                                    .skip = 0.3F};

    static constexpr float control(int id)
    {
        if (id == Groover::PARAM_GROUPING_MODE) { return static_cast<float>(kParams.groupingMode); }
        return kControls.at(static_cast<std::size_t>(id));
    }

   private:
    static constexpr std::array<float, Groover::PARAMS_LEN> kControls{
        kParams.beats,
        kParams.bars,
        kParams.rate,
        kStart,
        kLength,
        kParams.tupletDensity,
        kParams.tupletCount,
        kParams.ratchetDensity,
        kParams.ratchetCount,
        kParams.ratchetHighest,
        static_cast<float>(kParams.tupletSlots),
        kParams.density,
        kParams.ceiling,
        static_cast<float>(kParams.thinningPosition),
        kParams.baseVelocity / 10.0F,
        (kParams.velocityDepth + 1.0F) * 0.5F,
        static_cast<float>(kParams.variationRange),
        kParams.duration,
        (kParams.durationSpread + 1.0F) * 0.5F,
        (kParams.swing + 1.0F) * 0.5F,
        kParams.tupletRotation,
        kParams.ratchetRotation,
        kParams.densityRotation,
        kParams.velocityRotation,
        (kParams.skip + 1.0F) * 0.5F,
        0.0F,
        1.0F,
        1.0F,
        1.0F,
        0.0F,
        0.0F};

   public:
    static DisplayFrame::Input input()
    {
        const Loop loop = Loop::fit(kParams.beats * kParams.bars, kStart, kLength);
        return {.voices = kVoices,
                .adopted = true,
                .playing = kParams,
                .next = kParams,
                .nextLoop = loop,
                .voice = {.cursor = 0,
                          .firstBeat = loop.first,
                          .loopBeats = loop.length,
                          .loopBeat = loop.length - 1,
                          .elapsedSamples = 0.0F,
                          .beatPeriod = 24000.0F,
                          .skips = 0,
                          .skipAllowance = 0}};
    }
};

}  // namespace groover
