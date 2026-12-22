#pragma once

#include "../../helpers/CurrentStep.hpp"
#include "../../topology/Satellite.hpp"

class GrooverObservation;

struct GrooverChannel : Satellite, CurrentStep {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::GrooverChannel;

    enum ParamId { PARAMS_LEN };
    enum InputId { INPUTS_LEN };
    enum OutputId {
        OUTPUT_EOC,
        OUTPUT_EOB,
        OUTPUT_STEP,
        OUTPUT_VELOCITY,
        OUTPUT_DURATION,
        OUTPUT_GATE,
        OUTPUTS_LEN
    };
    enum LightId { LIGHTS_LEN };

    GrooverChannel();

    json_t* dataToJson() override
    {
        json_t* root = json_object();
        saveCurrentStep(root);
        return root;
    }
    void dataFromJson(json_t* root) override
    { loadCurrentStep(json_object_get(root, kCurrentStepKey)); }

    void onPortChange(const PortChangeEvent& event) override
    {
        const unsigned bit = 1U << event.portId;
        connected_ = event.connecting ? connected_ | bit : connected_ & ~bit;
        Satellite::onPortChange(event);
    }

   private:
    friend class GrooverObservation;
    [[nodiscard]] unsigned connected() const noexcept
    { return connected_; }

    unsigned connected_ = 0;
};
