#include "Spike.hpp"

#include <bit>

Spike::Spike()
    : Main(kNodeIdentity),
      observation_(*this,
                   INPUT_DRIVER,
                   INPUT_NEXT,
                   INPUT_RST,
                   OUTPUT_GATE,
                   PARAM_GATE,
                   PARAM_GATE_EXTENSION,
                   PARAM_DURATION,
                   kDurationCvInputs,
                   kDelayCvInputs)
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    for (int gate = 0; gate < kMaxGates; ++gate) {
        configSwitch(gateParamId(gate), 0.0F, 1.0F, 0.0F, string::f("Gate %d", gate + 1),
                     {"Off", "On"});
    }
    auto* duration =
        configParam<SpikeDurationQuantity>(PARAM_DURATION, 0.0F, 1.0F, 0.5F, "Gate duration");
    duration->spike = this;
    configSwitch(PARAM_MODE, 0.0F, 3.0F, 0.0F, "Driver and hold",
                 {"Clock S&H", "Phasor S&H", "Clock T&H", "Phasor T&H"});
    configInput(INPUT_DRIVER, "Clock or phasor");
    configInput(INPUT_NEXT, "Next or sampled relative phasor offset");
    configInput(INPUT_RST, "Reset");
    configInput(INPUT_DURATION_CV, "Gate duration CV");
    configInput(INPUT_DELAY, "Gate delay CV");
    for (int page = 1; page < kMaxPages; ++page) {
        const auto index = static_cast<std::size_t>(page);
        configInput(kDurationCvInputs[index], string::f("Page %d gate duration CV", page + 1));
        configInput(kDelayCvInputs[index], string::f("Page %d gate delay CV", page + 1));
    }
    configOutput(OUTPUT_GATE, "Gate");
    playheads_.fill(-1);
    forgetEdgeTimes();
}

void Spike::onPortChange(const PortChangeEvent& event)
{
    if (event.type == Port::INPUT && event.portId == INPUT_DRIVER && !event.connecting) {
        reinit(REINIT_POSITIONS | REINIT_TIMING | REINIT_GATES | REINIT_OUTPUTS);
    }
    observation_.onPortChange(event);
    if (event.type == Port::OUTPUT && event.portId == OUTPUT_GATE) {
        gatePath_ =
            event.connecting ? observation_.driverConnected() : observation_.rightDemand().out;
    }
}

void Spike::onMembersChange()
{
    outx_.release();
    outCut_ = {};
    observation_.bindRight();
}

void Spike::onReset(const ResetEvent& event)
{
    Main::onReset(event);
    reinit(REINIT_POSITIONS | REINIT_TIMING | REINIT_GATES | REINIT_DISPLAY);
    observation_.reset();
}

void Spike::onUnBypass(const UnBypassEvent& event)
{
    Main::onUnBypass(event);
    observation_.reset();
}

void Spike::onRandomize(const RandomizeEvent&)
{
    const int firstHidden = gateParamId(gateCount_);
    for (ParamQuantity* quantity : paramQuantities) {
        if (quantity->paramId < firstHidden && quantity->randomizeEnabled) {
            quantity->randomize();
        }
    }
}

json_t* Spike::dataToJson()
{
    json_t* root = json_object();
    json_object_set_new(root, "resetMode", json_integer(static_cast<int>(resetMode())));
    json_object_set_new(root, "clockTriggerDurationMode",
                        json_integer(static_cast<int>(clockDurationMode())));
    json_object_set_new(root, "gateCount", json_integer(gateCount()));
    json_object_set_new(root, "modxChanceMode", json_integer(static_cast<int>(modxChanceMode())));
    json_object_set_new(root, "allowReverseTrigger", json_boolean(allowReverse_));
    json_object_set_new(root, "connectEnds", json_boolean(connectEnds()));
    json_object_set_new(root, "rebaseOnReset", json_boolean(rebaseOnReset()));
    return root;
}

void Spike::dataFromJson(json_t* root)
{
    const json_t* value = root != nullptr ? json_object_get(root, "resetMode") : nullptr;
    if (json_is_integer(value) &&
        json_integer_value(value) == static_cast<int>(ResetMode::NextClock)) {
        setResetMode(ResetMode::NextClock);
    }
    else {
        setResetMode(ResetMode::Instant);
    }
    const json_t* mode =
        root != nullptr ? json_object_get(root, "clockTriggerDurationMode") : nullptr;
    setClockDurationMode(json_is_integer(mode) &&
                                 json_integer_value(mode) ==
                                     static_cast<int>(ClockDurationMode::Milliseconds)
                             ? ClockDurationMode::Milliseconds
                             : ClockDurationMode::Fraction);
    const json_t* reverse =
        root != nullptr ? json_object_get(root, "allowReverseTrigger") : nullptr;
    setAllowReverse(json_is_true(reverse));
    setConnectEnds(root != nullptr && json_is_true(json_object_get(root, "connectEnds")));
    setRebaseOnReset(root != nullptr && json_is_true(json_object_get(root, "rebaseOnReset")));
    const json_t* chance = root != nullptr ? json_object_get(root, "modxChanceMode") : nullptr;
    setModxChanceMode(json_is_integer(chance) && json_integer_value(chance) ==
                                                     static_cast<int>(ModxChanceMode::WholeStep)
                          ? ModxChanceMode::WholeStep
                          : ModxChanceMode::PerRatchet);
    const json_t* count = root != nullptr ? json_object_get(root, "gateCount") : nullptr;
    setGateCount(json_is_integer(count) ? chain_ui::validStepCount(json_integer_value(count))
                                        : kPageGates);
}

void Spike::forgetEdgeTimes() noexcept
{ lastEdgeTimes_.fill(-1.0); }

void Spike::clearPulses(helper::VoiceMask mask) noexcept
{
    delayMask_ = delayMask_.without(mask);
    for (const int voice : mask) {
        pulses_[static_cast<std::size_t>(voice)].reset();
    }
    for (const int voice : carryVoices_& mask) {
        const auto index = static_cast<std::size_t>(voice);
        for (auto running = carryPositions_[index]; running != 0; running &= running - 1U) {
            carries_[index][static_cast<std::size_t>(std::countr_zero(running))].reset();
        }
        carryPositions_[index] = 0;
        carryPending_[index] = 0;
    }
    carryVoices_ = carryVoices_.without(mask);
}

void Spike::reinit(unsigned parts) noexcept
{
    if ((parts & REINIT_POSITIONS) != 0) {
        playheads_.fill(-1);
        pendingResets_ = {};
        phasorVoices_ = {};
    }
    if ((parts & REINIT_TIMING) != 0) { forgetEdgeTimes(); }
    if ((parts & REINIT_GATES) != 0) { clearPulses(helper::VoiceMask::first(kMaxVoices)); }
    if ((parts & REINIT_DISPLAY) != 0) {
        displayGates_ = helper::segmentMask(0, observedGateCount_, observedGateCount_);
        displayActive_ = 0;
        observation_.staleShownGates();
    }
    if ((parts & REINIT_OUTPUTS) != 0) {
        observation_.publishGate({}, 1);
        outx_.publish(0);
        gatePath_ = false;
    }
}

Notices Spike::adoptNotices(Notices notices) noexcept
{
    if (notices.structural()) {
        adoptSelectors();
        observation_.bindLeft();
        observation_.bindRight();
        outx_.rebind();
        outx_.widen(observation_.voices());
    }
    displayGates_ = observation_.panelGates(gateCount_);
    return notices;
}

bool Spike::tickTrack() noexcept
{
    gatePattern_ = observation_.watchGatePattern(observedGateCount_);
    if (mode_ == Mode::PhasorTrack) { trackKnob_ = observation_.watchDuration(); }
    return observation_.tickReXKnobs(observedGateCount_);
}

void Spike::adoptSelectors() noexcept
{
    mode_ = static_cast<Mode>(observation_.selectedMode(PARAM_MODE));
    observedGateCount_ = gateCount_;
}
