#include "SpikeObservation.hpp"

void SpikeObservation::buildChains(const LeftBinding::Chain* members,
                                   helper::VoiceMask dueVoices,
                                   int gateCount,
                                   std::span<topology::StepChain> chains,
                                   bool panelDue) noexcept
{
    std::span<const topology::OperationSpec> operations;
    int inserted = 0;
    if (members != nullptr) {
        operations = std::span(members->operations.data(),
                               static_cast<std::size_t>(members->operationCount));
        if (members->inx != nullptr) { inserted = inXLanes_.inserted(); }
    }
    std::array<topology::ReXWindow, topology::kMaxReX> acquired{};
    for (const int voice : dueVoices) {
        if (members != nullptr) {
            EndpointObservation::rexWindows(acquired, *members, voice, panelDue, gateCount);
            panelDue = false;
        }
        if (voice == 0) {
            shownGatesStale_ |= acquired != shown_;
            shown_ = acquired;
        }
        chains[static_cast<std::size_t>(voice)] =
            topology::stepChain(gateCount, operations, acquired, inserted);
    }
}

void SpikeObservation::acquireChains(helper::VoiceMask dueVoices,
                                     int gateCount,
                                     std::span<topology::StepChain> chains,
                                     bool readKnobs) noexcept
{
    binding_.refresh(main_);
    const auto* members = binding_.members();
    if (members != nullptr && members->inx != nullptr) {
        const auto lanes = inXLanes_;
        inXLanes_.mode = EndpointObservation::inXMode(*members);
        EndpointObservation::inXWidths(inXLanes_.widths, *members);
        shownGatesStale_ |= inXLanes_ != lanes;
    }
    buildChains(members, dueVoices, gateCount, chains, readKnobs);
}

void SpikeObservation::acquireReXChains(helper::VoiceMask dueVoices,
                                        int gateCount,
                                        std::span<topology::StepChain> chains) noexcept
{
    binding_.refresh(main_);
    buildChains(binding_.members(), dueVoices, gateCount, chains, false);
}

bool SpikeObservation::tickReXKnobs(int gateCount) noexcept
{
    binding_.refresh(main_);
    const auto* members = binding_.members();
    return members != nullptr && EndpointObservation::tickReXKnobs(*members, gateCount);
}

std::uint64_t SpikeObservation::panelGates(int gateCount) noexcept
{
    binding_.refresh(main_);
    const auto* members = binding_.members();
    std::span<const topology::OperationSpec> operations;
    auto lanes = inXLanes_;
    if (members != nullptr) {
        operations = std::span(members->operations.data(),
                               static_cast<std::size_t>(members->operationCount));
        EndpointObservation::rexPanelWindows(shown_, *members, gateCount, false);
        if (members->inx != nullptr) {
            lanes.mode = EndpointObservation::inXMode(*members);
            EndpointObservation::inXWidths(lanes.widths, *members);
        }
    }
    shownGatesStale_ = lanes != inXLanes_;
    return topology::stepChain(gateCount, operations, shown_, lanes.inserted()).played(lanes);
}

void SpikeObservation::bindLeft() noexcept
{
    binding_.refresh(main_);
    const auto* members = binding_.members();
    reXCvPatched_ = members != nullptr && EndpointObservation::reXCvConnected(*members);
    reXTriggerPatched_ = members != nullptr && EndpointObservation::reXTriggerPatched(*members);
}

void SpikeObservation::bindRight() noexcept
{
    gait_ = nullptr;
    outMembers_ = {};
    outPages_ = {};
    outDemand_ = false;
    std::size_t page = 0;
    for (Connectable* member : static_cast<Connectable&>(main_).chainMembers(ChainSide::Right)) {
        if (member->identity() == NodeIdentity::GaitX) { gait_ = static_cast<GaitX*>(member); }
        else if (member->identity() == NodeIdentity::OutX) {
            outMembers_[page++] = static_cast<OutX*>(member);
        }
    }
    gaitDemand_ = gait_ != nullptr ? gait_->connectedOutputMask() : 0;
}

SpikeObservation::RightDemand SpikeObservation::acquireRightDemand() noexcept
{
    gaitDemand_ = gait_ != nullptr ? gait_->connectedOutputMask() : 0;
    outDemand_ = false;
    for (std::size_t index = 0; index < outPages_.size(); ++index) {
        OutX* const member = outMembers_[index];
        if (member == nullptr) { break; }
        auto& page = outPages_[index];
        page.patched = member->connectedOutputMask();
        if (page.patched == 0) { continue; }
        outDemand_ = true;
        page.normalled = member->params[OutX::PARAM_NORMALLED].getValue() > 0.5F;
        page.cut = member->params[OutX::PARAM_CUT].getValue() > 0.5F;
    }
    return {.gait = gaitDemand_, .out = outDemand_};
}

void SpikeObservation::publishGaitChannels(int channels) noexcept
{
    for (int output = 0; output < GaitX::OUTPUTS_LEN; ++output) {
        if (((gaitDemand_ >> output) & 1U) != 0) {
            gait_->publishChannels(static_cast<GaitX::OutputId>(output), channels);
        }
    }
}
