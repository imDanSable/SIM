#pragma once

#include "../../topology/Satellite.hpp"
#include "Mft.hpp"

struct MftSatellite : Satellite {
    using Satellite::Satellite;

    static constexpr auto kBankKey = "bank";
    static constexpr auto kGestureKey = "gesture";

    bool poly() const
    { return identity() == NodeIdentity::MftPoly; }

    Mft::Gesture gesture = Mft::Gesture::Turn;
    int bank = 0;

    json_t* dataToJson() override
    {
        auto* data = json_pack("{s:i}", kGestureKey, static_cast<int>(gesture));
        if (!poly()) { json_object_set_new(data, kBankKey, json_integer(bank)); }
        return data;
    }

    void dataFromJson(json_t* data) override
    {
        const auto choice = json_integer_value(json_object_get(data, kGestureKey));
        gesture = choice >= 0 && choice < static_cast<int>(Mft::kGestureLabels.size())
                      ? static_cast<Mft::Gesture>(choice)
                      : Mft::Gesture::Turn;
        const auto selected = json_integer_value(json_object_get(data, kBankKey));
        bank = selected >= 0 && selected < Mft::kBanks ? selected : 0;
        noteMainStructure();
    }
};

struct MftBank : MftSatellite {
    MftBank() : MftSatellite(NodeIdentity::MftBank)
    {
        config(0, 0, Mft::kPositions, 0);
        for (int i = 0; i < getNumOutputs(); ++i) {
            configOutput(i, "Knob " + std::to_string(i + 1));
        }
    }
};

struct MftPoly : MftSatellite {
    MftPoly() : MftSatellite(NodeIdentity::MftPoly)
    {
        config(0, 0, Mft::kBanks, 0);
        for (int i = 0; i < getNumOutputs(); ++i) {
            configOutput(i, "Bank " + std::to_string(i + 1));
        }
    }
};
