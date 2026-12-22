#pragma once

#include "../../chain/SequenceObservation.hpp"
#include "../../helpers/SchmittLevels.hpp"

class ViaObservation final : public SequenceObservation {
   public:
    ViaObservation(Connectable& main, int sourceInput, int mainOutput) noexcept;

    [[nodiscard]] bool demanded() const noexcept
    { return SequenceObservation::demanded(); }

    [[nodiscard]] std::span<const topology::OperationSpec> acquire(
        bool readControls,
        topology::LayoutFacts& facts) noexcept
    {
        facts.baseLength = EndpointObservation::baseLength(main_, sourceInput_, inputConnected_);
        return acquireMembers(readControls, facts);
    }
    void acquireSources(topology::RuntimeValues& values,
                        const topology::ValueRecipe& recipe,
                        const topology::LayoutFacts& facts) noexcept
    {
        const auto* bound = members();
        if (bound != nullptr) {
            EndpointObservation::addRecipeSources(values, recipe, main_, sourceInput_, *bound,
                                                  facts);
        }
    }
    [[nodiscard]] bool baseWidthMoved() noexcept
    {
        const int base = main_.inputs[sourceInput_].getChannels();
        if (base == baseWidth_) { return false; }
        baseWidth_ = base;
        return true;
    }
    bool clockTriggered(int clockInput) noexcept
    {
        return clockTrigger_.process(main_.inputs[clockInput].getVoltage(), helper::kSchmittLow,
                                     helper::kSchmittHigh);
    }
    void onPortChange(const Module::PortChangeEvent& event) noexcept;
    void bindChain() noexcept
    {
        bindRight();
        bindLeft();
    }

   private:
    int sourceInput_;
    bool inputConnected_ = false;
    int baseWidth_ = 0;
    rack::dsp::SchmittTrigger clockTrigger_{};
};
