#include "GrooverChoke.hpp"

#include "Tooltips.hpp"

#include <cmath>
#include <cstdint>

namespace {
constexpr const char* kChokesKey = "chokes";

struct SlewQuantity : HelpfulDescription<rack::engine::ParamQuantity> {
    float getDisplayValue() override
    { return GrooverChoke::slewMs(getValue()); }
    void setDisplayValue(float ms) override
    { setImmediateValue(std::cbrt(ms / GrooverChoke::kSlewMs)); }
};
}  // namespace

GrooverChoke::GrooverChoke() : Connectable(kNodeIdentity)
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configParam<SlewQuantity>(PARAM_SLEW, 0.0F, 1.0F, std::cbrt(5.0F / kSlewMs), "Slew", " ms")
        ->description =
        "Time a choked channel's velocity and duration take to fall from 10 V to 0 V";
}

json_t* GrooverChoke::dataToJson()
{
    json_t* root = json_object();
    json_t* chokes = json_array();
    for (const auto targets : targets_) {
        json_array_append_new(chokes, json_integer(targets.bits()));
    }
    json_object_set_new(root, kChokesKey, chokes);
    return root;
}

void GrooverChoke::dataFromJson(json_t* root)
{
    const json_t* chokes = json_object_get(root, kChokesKey);
    for (int choker = 0; choker < kChannels; ++choker) {
        const auto bits = json_integer_value(json_array_get(chokes, static_cast<size_t>(choker)));
        targets_[static_cast<std::size_t>(choker)] =
            helper::VoiceMask::fromBits(static_cast<std::uint16_t>(bits));
    }
}

void GrooverChoke::onReset(const ResetEvent& event)
{
    Connectable::onReset(event);
    targets_ = {};
}
