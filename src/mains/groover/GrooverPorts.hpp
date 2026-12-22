#pragma once

#include <array>

struct GrooverPorts {
    static constexpr int kMaxVoices = 16;

    enum ParamId {
        PARAM_BEATS,
        PARAM_BARS,
        PARAM_RATE,
        PARAM_START,
        PARAM_LENGTH,
        PARAM_TUPLET,
        PARAM_TUPLET_COUNT,
        PARAM_RATCHET,
        PARAM_RATCHET_COUNT,
        PARAM_RATCHET_HIGHEST,
        PARAM_TUPLET_SLOTS,
        PARAM_DENSITY,
        PARAM_CEILING,
        PARAM_THINNING_POSITION,
        PARAM_BASE_VELOCITY,
        PARAM_VELOCITY_DEPTH,
        PARAM_VARIATION_RANGE,
        PARAM_DURATION,
        PARAM_DURATION_SPREAD,
        PARAM_SWING,
        PARAM_TUPLET_ROTATION,
        PARAM_RATCHET_ROTATION,
        PARAM_DENSITY_ROTATION,
        PARAM_VELOCITY_ROTATION,
        PARAM_SKIP,
        PARAM_RANDOM_RANK,
        PARAM_RANK_TUPLET,
        PARAM_RANK_RATCHET,
        PARAM_RANK_DENSITY,
        PARAM_RANK_VELOCITY,
        PARAM_RANK_DURATION,
        PARAMS_LEN,
        PARAM_SOLO = PARAMS_LEN * kMaxVoices,
        PARAM_MUTE = PARAM_SOLO + kMaxVoices,
        PARAM_SWING_MODE = PARAM_MUTE + kMaxVoices,
        PARAM_SWING_BYPASS = PARAM_SWING_MODE + kMaxVoices,
        PARAM_SWING_BYPASS_ALL = PARAM_SWING_BYPASS + kMaxVoices,
        PARAM_GROUPING_MODE = PARAM_SWING_BYPASS_ALL + 1,
        PARAM_SELECT = PARAM_GROUPING_MODE + kMaxVoices,
        PARAMS_TOTAL = PARAM_SELECT + kMaxVoices
    };
    static constexpr std::array kLayerBanks{PARAM_SWING_MODE, PARAM_SWING_BYPASS,
                                            PARAM_GROUPING_MODE};
    static constexpr int kLayerControls = PARAMS_LEN + static_cast<int>(kLayerBanks.size());

    static constexpr int layerParam(int layer, int control)
    {
        if (control < PARAMS_LEN) { return layer * PARAMS_LEN + control; }
        return kLayerBanks[static_cast<std::size_t>(control - PARAMS_LEN)] + layer;
    }

    static constexpr int panelParam(int layer, int id)
    {
        if (id < PARAM_SOLO) { return layerParam(layer, id % PARAMS_LEN); }
        for (const int first : kLayerBanks) {
            if (id >= first && id < first + kMaxVoices) { return first + layer; }
        }
        return id;
    }

    static constexpr std::array<int, 5> kRankStageParams{PARAM_RANK_TUPLET, PARAM_RANK_DENSITY,
                                                         PARAM_RANK_RATCHET, PARAM_RANK_VELOCITY,
                                                         PARAM_RANK_DURATION};
    enum InputId {
        INPUT_CLOCK,
        INPUT_RESET,
        INPUT_START_CV,
        INPUT_LENGTH_CV,
        INPUT_TUPLET_CV,
        INPUT_RATCHET_CV,
        INPUT_DENSITY_CV,
        INPUT_CEILING_CV,
        INPUT_BASE_VELOCITY_CV,
        INPUT_VELOCITY_DEPTH_CV,
        INPUT_DURATION_CV,
        INPUT_DURATION_SPREAD_CV,
        INPUT_SWING_CV,
        INPUT_TUPLET_ROTATION_CV,
        INPUT_RATCHET_ROTATION_CV,
        INPUT_DENSITY_ROTATION_CV,
        INPUT_VELOCITY_ROTATION_CV,
        INPUT_SKIP_CV,
        INPUT_RANDOM_RANK_CV,
        INPUTS_LEN
    };
    enum OutputId {
        OUTPUT_EOC,
        OUTPUT_EOB,
        OUTPUT_GATE,
        OUTPUT_VELOCITY,
        OUTPUT_DURATION,
        OUTPUTS_LEN
    };
    enum LightId { LIGHTS_LEN };
};
