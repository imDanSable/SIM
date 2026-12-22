#include "Phi.hpp"

#include "../../helpers/DurationQuantity.hpp"

#include <cmath>

namespace {

struct GateDurationQuantity : DurationQuantity {
    Phi* phi = nullptr;

    [[nodiscard]] bool usesMilliseconds() const noexcept override
    {
        return phi == nullptr || (phi->driverMode() == Phi::DriverMode::Clock &&
                                  phi->clockDurationMode() == Phi::ClockDurationMode::Milliseconds);
    }
};

}  // namespace

Phi::Phi()
    : Main(kNodeIdentity),
      observation_(*this, INPUT_CV, INPUT_CLOCK, INPUT_NEXT, INPUT_RST, OUTPUT, OUTPUT_GATE)
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configInput(INPUT_CV, "Poly");
    configInput(INPUT_CLOCK, "Clock or phasor");
    configInput(INPUT_NEXT, "Next");
    configInput(INPUT_RST, "Reset");
    configOutput(OUTPUT, "CV");
    configOutput(OUTPUT_GATE, "Step gate");
    configSwitch(PARAM_DRIVER_MODE, 0.0F, 1.0F, 0.0F, "Driver", {"Clock", "Phasor"})
        ->randomizeEnabled = false;
    configSwitch(PARAM_HOLD_MODE, 0.0F, 1.0F, 0.0F, "Hold", {"S&H", "T&H"})->randomizeEnabled =
        false;
    auto* duration =
        configParam<GateDurationQuantity>(PARAM_GATE_DURATION, 1e-3F, 1.0F, 1e-3F, "Gate duration");
    duration->phi = this;
    for (int step = 0; step < 16; ++step) {
        lights[LIGHT_STEP + (step * kStepLightColours)].setBrightness(0.02F);
    }
    observation_.bindChain();
}

void Phi::onPortChange(const PortChangeEvent& event)
{
    if (event.type == Port::OUTPUT) { reinit(event.portId == OUTPUT ? REINIT_MAIN : REINIT_GATE); }
    observation_.onPortChange(event);
    if (event.type == Port::INPUT && event.portId == INPUT_CLOCK) { showStep(); }
}

void Phi::onMembersChange()
{
    outx_.release();
    observation_.bindChain();
}

void Phi::onUnBypass(const UnBypassEvent&)
{ reinit(REINIT_MAIN | REINIT_GATE | REINIT_MODX_STAMPS); }

void Phi::onSampleRateChange(const SampleRateChangeEvent&)
{ reinit(REINIT_MODX_STAMPS); }

void Phi::onReset(const ResetEvent& event)
{
    Main::onReset(event);
    reinit(REINIT_POSITIONS);
}

void Phi::clearGatePulses() noexcept
{
    gatePulses_ = {};
    activeGateVoices_ = 0;
}

void Phi::reinit(unsigned parts) noexcept
{
    if ((parts & REINIT_POSITIONS) != 0) {
        playheads_ = {};
        showStep();
    }
    if ((parts & REINIT_MAIN) != 0) { publishedMainVoices_ = -1; }
    if ((parts & REINIT_GATE) != 0) { publishedGateVoices_ = -1; }
    if ((parts & REINIT_MODX_STAMPS) != 0) {
        for (auto& state : modVoices_) {
            state.lastClockFrame = -1;
        }
    }
}

void Phi::adoptSelectors() noexcept
{
    phasorDriver_ = observation_.phasorMode(PARAM_DRIVER_MODE);
    trackHold_ = observation_.trackMode(PARAM_HOLD_MODE);
    observation_.adoptStepCount(stepCount_);
}

void Phi::adoptStructure(Step& step) noexcept
{
    adoptSelectors();
    observation_.adoptReXInputs();
    step.initialize = true;
    step.structural = true;
    const auto& consumers = observation_.rightConsumers();
    outxPatched_ = false;
    for (std::size_t page = 0; page < outxPages_.size(); ++page) {
        auto* member = consumers.outx[page];
        outxPages_[page].patched = member != nullptr ? member->connectedOutputMask() : 0;
        outxPatched_ = outxPatched_ || outxPages_[page].patched != 0;
    }
    gaitMask_ = consumers.gait != nullptr ? consumers.gait->connectedOutputMask() : 0;
    outx_.rebind();
    publishedGaitVoices_ = -1;
    const auto identity = observation_.modxIdentity();
    if (identity != modxIdentity_) {
        modVoices_ = {};
        modxIdentity_ = identity;
        publishedMainVoices_ = -1;
    }
}

void Phi::latchOutxModes(const Step& step) noexcept
{
    const auto& members = observation_.rightConsumers().outx;
    if (step.physicalGateDemanded) { outxCut_ = false; }
    for (std::size_t page = 0; page < outxPages_.size(); ++page) {
        auto& jacks = outxPages_[page];
        if (jacks.patched == 0) { continue; }
        jacks.normalled = observation_.outxNormalledMode(*members[page]);
        if (step.physicalGateDemanded) {
            jacks.cut = observation_.outxCutMode(*members[page]);
            outxCut_ = outxCut_ || jacks.cut;
        }
    }
}

void Phi::resetGatePeriods() noexcept
{
    clockPeriods_ = {};
    lastClockTimes_ = {};
    clockPeriodKnown_ = {};
    gateClockTime_ = 0.0;
    fractionTimingActive_ = false;
    phaseElapsed_ = {};
}

void Phi::measureModxPeriods(const PhiObservation::Sample& sample, const ProcessArgs& args) noexcept
{
    if (sample.resetEdge) { reinit(REINIT_MODX_STAMPS); }
    for (int voice = 0; voice < sample.voices; ++voice) {
        if ((sample.clockEdges & (1U << voice)) == 0) { continue; }
        auto& state = modVoices_[static_cast<std::size_t>(voice)];
        if (state.lastClockFrame >= 0) {
            state.period = static_cast<float>(args.frame - state.lastClockFrame) * args.sampleTime;
        }
        state.lastClockFrame = args.frame;
    }
}

void Phi::showStep() noexcept
{
    const int playhead = observation_.driverConnected() ? playheads_[0] : -1;
    const int selected =
        modxIdentity_ != 0 && playhead >= 0 ? modVoices_[0].selectedPosition : playhead;
    const bool ratchets = modxIdentity_ != 0 && (modxRepeatVoices_ & 1U) != 0;
    moveStepLight(publishedStep_, ratchets ? -1 : playhead, 0, 0.02F);
    moveStepLight(publishedJump_, selected != playhead ? selected : -1, 1, 0.0F);
    moveStepLight(publishedRatchet_, ratchets ? playhead : -1, 2, 0.0F);
}

void Phi::moveStepLight(int& published, int step, int colour, float dim) noexcept
{
    if (step == published) { return; }
    if (published >= 0) {
        lights[LIGHT_STEP + ((published % 16) * kStepLightColours) + colour].setBrightness(dim);
    }
    published = step;
    if (published >= 0) {
        lights[LIGHT_STEP + ((published % 16) * kStepLightColours) + colour].setBrightness(1.0F);
    }
}

void Phi::restartModx(int voices, std::uint16_t restartVoices) noexcept
{
    for (int voice = 0; voice < voices; ++voice) {
        const auto bit = static_cast<std::uint16_t>(1U << voice);
        if ((restartVoices & bit) == 0) { continue; }
        auto& state = modVoices_[static_cast<std::size_t>(voice)];
        state.selectedPosition = -1;
        state.publicationValid = false;
    }
    modxGlidingVoices_ &= static_cast<std::uint16_t>(~restartVoices);
}

Phi::DriverMode Phi::driverMode() const noexcept
{
    return static_cast<DriverMode>(
        static_cast<int>(std::round(const_cast<Phi*>(this)->params[PARAM_DRIVER_MODE].getValue())));
}

Phi::HoldMode Phi::holdMode() const noexcept
{
    return static_cast<HoldMode>(
        static_cast<int>(std::round(const_cast<Phi*>(this)->params[PARAM_HOLD_MODE].getValue())));
}

bool Phi::allowReverse() const noexcept
{ return allowReverse_; }

void Phi::setAllowReverse(bool enabled) noexcept
{ allowReverse_ = enabled; }

Phi::ResetMode Phi::resetMode() const noexcept
{ return resetMode_; }

void Phi::setResetMode(ResetMode mode) noexcept
{ resetMode_ = mode; }

Phi::ClockDurationMode Phi::clockDurationMode() const noexcept
{ return clockDurationMode_.load(std::memory_order_relaxed); }

void Phi::setClockDurationMode(ClockDurationMode mode) noexcept
{ clockDurationMode_.store(mode, std::memory_order_relaxed); }

bool Phi::connectEnds() const noexcept
{ return connectEnds_; }

void Phi::setConnectEnds(bool enabled) noexcept
{ connectEnds_ = enabled; }

bool Phi::rebaseOnReset() const noexcept
{ return rebaseOnReset_; }

void Phi::setRebaseOnReset(bool enabled) noexcept
{ rebaseOnReset_ = enabled; }

void Phi::setStepCount(int stepCount) noexcept
{ stepCount_ = chain_ui::validStepCount(stepCount); }

json_t* Phi::dataToJson()
{
    json_t* root = json_object();
    json_object_set_new(root, "allowReverseTrigger", json_boolean(allowReverse()));
    json_object_set_new(root, "resetMode", json_integer(static_cast<int>(resetMode())));
    json_object_set_new(root, "clockGateDurationMode",
                        json_integer(static_cast<int>(clockDurationMode())));
    json_object_set_new(root, "connectEnds", json_boolean(connectEnds()));
    json_object_set_new(root, "rebaseOnReset", json_boolean(rebaseOnReset()));
    json_object_set_new(root, "stepCount", json_integer(stepCount()));
    return root;
}

void Phi::dataFromJson(json_t* root)
{
    if (const json_t* value =
            root != nullptr ? json_object_get(root, "allowReverseTrigger") : nullptr) {
        setAllowReverse(json_is_true(value));
    }
    const json_t* value = root != nullptr ? json_object_get(root, "resetMode") : nullptr;
    if (json_is_integer(value) &&
        json_integer_value(value) == static_cast<int>(ResetMode::NextClock)) {
        setResetMode(ResetMode::NextClock);
    }
    else {
        setResetMode(ResetMode::Instant);
    }
    const json_t* durationMode =
        root != nullptr ? json_object_get(root, "clockGateDurationMode") : nullptr;
    if (durationMode == nullptr && root != nullptr) {
        durationMode = json_object_get(root, "clockTriggerDurationMode");
    }
    setClockDurationMode(json_is_integer(durationMode) &&
                                 json_integer_value(durationMode) ==
                                     static_cast<int>(ClockDurationMode::Fraction)
                             ? ClockDurationMode::Fraction
                             : ClockDurationMode::Milliseconds);
    const json_t* gateLength = root != nullptr ? json_object_get(root, "gateLength") : nullptr;
    if (json_is_number(gateLength)) {
        const auto fraction = static_cast<float>(json_number_value(gateLength));
        params[PARAM_GATE_DURATION].setValue(math::clamp(fraction, 0.001F, 1.0F));
        setClockDurationMode(ClockDurationMode::Fraction);
    }
    setConnectEnds(root != nullptr && json_is_true(json_object_get(root, "connectEnds")));
    setRebaseOnReset(root != nullptr && json_is_true(json_object_get(root, "rebaseOnReset")));
    const json_t* count = root != nullptr ? json_object_get(root, "stepCount") : nullptr;
    setStepCount(json_is_integer(count) ? chain_ui::validStepCount(json_integer_value(count))
                                        : chain_ui::kDefaultStepCount);
}
