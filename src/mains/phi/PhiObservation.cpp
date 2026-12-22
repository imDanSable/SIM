#include "PhiObservation.hpp"

PhiObservation::PhiObservation(Module& main,
                               int sourceInput,
                               int clockInput,
                               int nextInput,
                               int resetInput,
                               int mainOutput,
                               int gateOutput) noexcept
    : main_(main),
      sourceInput_(sourceInput),
      clockInput_(clockInput),
      nextInput_(nextInput),
      resetInput_(resetInput),
      mainOutput_(mainOutput),
      gateOutput_(gateOutput)
{
}

float PhiObservation::gateDuration(int paramId) noexcept
{ return main_.params[paramId].getValue(); }

ModX::Step PhiObservation::acquireModxStep(int step,
                                           bool mainDue,
                                           bool gateDue,
                                           bool firstStepRead) noexcept
{
    const auto* members = binding_.members();
    if (members == nullptr || members->modx == nullptr) { return {}; }
    if (firstStepRead) { members->modx->beginStep(); }
    return members->modx->acquireStep(step, mainDue, gateDue);
}

bool PhiObservation::tickReXKnobs() noexcept
{
    const auto* members = binding_.members();
    return members != nullptr && EndpointObservation::tickReXKnobs(*members, stepCount_);
}

const PhiObservation::RightConsumers& PhiObservation::bindChain() noexcept
{
    auto& main = static_cast<Connectable&>(main_);
    if (binding_.refresh(main_) || binding_.members() == nullptr) {
        cachedLayoutValid_ = false;
        cachedRecipeMask_ = 0;
        inXWidthsValid_ = false;
    }
    rightConsumers_ = {};
    std::size_t page = 0;
    for (Connectable* member : main.chainMembers(ChainSide::Right)) {
        if (member->identity() == NodeIdentity::GaitX) {
            rightConsumers_.gait = static_cast<GaitX*>(member);
        }
        else if (member->identity() == NodeIdentity::OutX) {
            rightConsumers_.outx[page++] = static_cast<OutX*>(member);
        }
    }
    return rightConsumers_;
}

void PhiObservation::publishGateChannels(int voices) noexcept
{
    auto& output = main_.outputs[gateOutput_];
    if (output.getChannels() == voices) { return; }
    output.setChannels(voices);
}

void PhiObservation::publishGateVoltages(int voices, std::uint16_t high) noexcept
{
    auto& output = main_.outputs[gateOutput_];
    for (int voice = 0; voice < voices; ++voice) {
        output.setVoltage((high & (1U << voice)) != 0 ? 10.0F : 0.0F, voice);
    }
}

bool PhiObservation::outxNormalledMode(OutX& outx) noexcept
{ return outx.params[OutX::PARAM_NORMALLED].getValue() > 0.5F; }

bool PhiObservation::outxCutMode(OutX& outx) noexcept
{ return outx.params[OutX::PARAM_CUT].getValue() > 0.5F; }

void PhiObservation::acquireImpl(std::uint16_t dueVoices,
                                 bool readValue,
                                 bool panelDue,
                                 bool readKnobs,
                                 bool widthsDue,
                                 void* context,
                                 SelectPosition select,
                                 ReceiveValue receive) noexcept
{
    const auto* members = binding_.members();
    if (members == nullptr) { return; }

    const auto operations =
        std::span(members->operations.data(), static_cast<std::size_t>(members->operationCount));
    const bool cacheLayout = members->operationCount > 0;
    auto facts = cachedLayoutValid_ ? cachedLayoutFacts_ : topology::LayoutFacts{};
    if (!cachedLayoutValid_ || panelDue) {
        facts.baseLength = EndpointObservation::baseLength(main_, sourceInput_, sourceConnected_);
        EndpointObservation::inXMode(facts, *members);
    }
    const bool refreshWidths = members->inx != nullptr && (widthsDue || !inXWidthsValid_);
    if (refreshWidths) {
        EndpointObservation::inXWidths(inXPortChannels_, *members);
        inXWidthsValid_ = true;
    }
    facts.inX.widths = inXPortChannels_;
    bool commonFactsChanged = !cachedLayoutValid_ ||
                              facts.baseLength != cachedLayoutFacts_.baseLength ||
                              facts.inX.mode != cachedLayoutFacts_.inX.mode ||
                              (refreshWidths && facts.inX.widths != cachedLayoutFacts_.inX.widths);
    topology::RuntimeValues values;
    auto& layout = cachedLayout_;
    bool layoutValid = cachedLayoutValid_;
    const bool rexLive = reXCvPatched_;
    if (!rexLive && (panelDue || !cachedLayoutValid_)) {
        EndpointObservation::rexFacts(facts, *members, 0, readKnobs, stepCount_);
        readKnobs = false;
        commonFactsChanged = commonFactsChanged || facts.rex != cachedLayoutFacts_.rex;
    }
    for (int voice = 0; voice < voices_; ++voice) {
        if ((dueVoices & (1U << voice)) == 0) { continue; }
        bool rexChanged = false;
        if (rexLive) {
            EndpointObservation::rexFacts(facts, *members, voice, readKnobs, stepCount_);
            readKnobs = false;
            rexChanged = facts.rex != cachedLayoutFacts_.rex;
        }
        if (!layoutValid || commonFactsChanged || rexChanged) {
            layout = topology::stepChain(facts.baseLength, stepCount_, operations, facts.rex,
                                         facts.inX.inserted());
            cachedLayoutFacts_ = facts;
            cachedLayoutValid_ = cacheLayout;
            cachedRecipeMask_ = 0;
            commonFactsChanged = false;
            layoutValid = true;
        }
        const int position = select(context, voice, layout.length);
        if (!readValue) { continue; }

        const std::uint64_t recipeBit =
            position >= 0 && position < chain_ui::kMaxStepCount ? std::uint64_t{1} << position : 0;
        topology::ValueRecipe recipe;
        if (recipeBit != 0 && (cachedRecipeMask_ & recipeBit) != 0) {
            recipe = cachedRecipes_[static_cast<std::size_t>(position)];
        }
        else {
            recipe = topology::recipe(layout.route(position, facts.inX), facts.inX);
            if (recipeBit != 0) {
                cachedRecipes_[static_cast<std::size_t>(position)] = recipe;
                cachedRecipeMask_ |= recipeBit;
            }
        }
        EndpointObservation::addRecipeSources(values, recipe, main_, sourceInput_, *members, facts);
        const auto selected = topology::evaluateVoltage(recipe, voice, values);
        receive(context, voice, selected);
    }
}

void PhiObservation::publish(int voices,
                             std::uint16_t dueVoices,
                             std::span<const topology::ResolvedValue> held,
                             bool checkWidth) noexcept
{
    auto& output = main_.outputs[mainOutput_];
    if (checkWidth) {
        if (output.getChannels() != voices) { output.setChannels(voices); }
    }
    for (int voice = 0; voice < voices; ++voice) {
        if ((dueVoices & (1U << voice)) == 0) { continue; }
        output.setVoltage(held[static_cast<std::size_t>(voice)].value, voice);
    }
}

void PhiObservation::onPortChange(const Module::PortChangeEvent& event) noexcept
{
    if (event.type == Port::INPUT && event.portId == sourceInput_) {
        sourceConnected_ = event.connecting;
        cachedLayoutValid_ = false;
        cachedRecipeMask_ = 0;
        baseWidth_ = -1;
    }
    else if (event.type == Port::INPUT && event.portId == clockInput_) {
        clockConnected_ = event.connecting;
        resetClockDetectors();
    }
    else if (event.type == Port::INPUT && event.portId == nextInput_) {
        nextConnected_ = event.connecting;
        resetNextDetectors();
        reverseNextEdges_ = 0;
    }
    else if (event.type == Port::INPUT && event.portId == resetInput_) {
        resetConnected_ = event.connecting;
        resetDetector_.forgetLevel();
    }
    else if (event.type == Port::OUTPUT && event.portId == mainOutput_) {
        outputConnected_ = event.connecting;
    }
    else if (event.type == Port::OUTPUT && event.portId == gateOutput_) {
        gateOutputConnected_ = event.connecting;
    }
    else {
        return;
    }
}

void PhiObservation::initializeForAdd() noexcept
{
    cachedLayoutValid_ = false;
    cachedRecipeMask_ = 0;
    sourceConnected_ = main_.inputs[sourceInput_].isConnected();
    clockConnected_ = main_.inputs[clockInput_].isConnected();
    nextConnected_ = main_.inputs[nextInput_].isConnected();
    resetConnected_ = main_.inputs[resetInput_].isConnected();
    resetDetector_.forgetLevel();
    outputConnected_ = main_.outputs[mainOutput_].isConnected();
    gateOutputConnected_ = main_.outputs[gateOutput_].isConnected();
}
