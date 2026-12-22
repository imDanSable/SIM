#pragma once

#include "../../plugin.hpp"
#include "../../topology/Connectable.hpp"
#include "ViaObservation.hpp"

struct Via : Main<Via> {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::Via;
    enum ParamId { PARAMS_LEN };
    enum InputId { INPUT, INPUT_CLK, INPUTS_LEN };
    enum OutputId { OUTPUT, OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    Via();
    void onPortChange(const PortChangeEvent& event) override;
    void onMembersChange() override
    {
        observation_.bindChain();
        layoutValid_ = false;
    }

   private:
    friend class Main<Via>;
    void route(const ProcessArgs& args, Notices notices);
    void publishSequence(bool readControls) noexcept;
    enum class HoldMode { Sample = 0, Track = 1 };
    HoldMode mode_ = HoldMode::Track;
    ViaObservation observation_;
    topology::LayoutFacts facts_{};
    topology::StepChain layout_{};
    bool layoutValid_ = false;
};

extern template class Main<Via>;
