#include "Gmod.hpp"

#include "../../helpers/RatioEdit.hpp"
#include "../../helpers/ResetDetector.hpp"
#include "../../helpers/SchmittLevels.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kHold = 1e-9;
constexpr double kOnGrid = 1e-6;

}  // namespace

Gmod::Gmod()
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configParam(PARAM_LENGTH_DIV, 1.0F, 16.0F, 16.0F, "Duration divider")->snapEnabled = true;
    configParam(PARAM_LENGTH_MUL, 1.0F, 16.0F, 1.0F, "Duration multiplier")->snapEnabled = true;
    configParam(PARAM_DLY_DIV, 1.0F, 16.0F, 16.0F, "Delay divider")->snapEnabled = true;
    configParam(PARAM_DLY_MUL, 0.0F, 15.0F, 0.0F, "Delay multiplier")->snapEnabled = true;
    configSwitch(PARAM_MODE, 0.0F, 1.0F, 0.0F, "Mode", {"Clock", "Phasor"});
    configSwitch(PARAM_SNAP, 0.0F, 2.0F, 2.0F, "Snap", {"Off", "Duration", "Delay"});
    configButton(PARAM_RESET_BUTTON, "Reset");
    configInput(INPUT_DRIVER, "Phasor or clock");
    configInput(INPUT_TRIGGER, "Trigger");
    configInput(INPUT_LENGTH_DIV_CV, "Duration divider CV");
    configInput(INPUT_LENGTH_MUL_CV, "Duration multiplier CV");
    configInput(INPUT_DLY_DIV_CV, "Delay divider CV");
    configInput(INPUT_DLY_MUL_CV, "Delay multiplier CV");
    configInput(INPUTS_RESET, "Reset");
    configParam(PARAM_STRENGTH, 0.0F, 1.0F, 1.0F, "Strength", "%", 0.0F, 100.0F);
    configInput(INPUT_STRENGTH_CV, "Strength CV");
    configOutput(OUTPUT_GATEOUT, "Gate");
}

void Gmod::process(const ProcessArgs& args)
{
    const bool phasor = params[PARAM_MODE].getValue() > 0.5F;
    if (phasor != phasor_) [[unlikely]] { changeMode(phasor); }
    const int channels =
        std::max({1, inputs[INPUT_DRIVER].getChannels(), inputs[INPUT_TRIGGER].getChannels()});
    if (channels != activeChannels_) [[unlikely]] { adoptChannels(channels); }
    const bool resetEdge = resetInput_.process(inputs[INPUTS_RESET].getVoltage(),
                                               helper::kSchmittLow, helper::kSchmittHigh);
    if (resetButton_.process(params[PARAM_RESET_BUTTON].getValue() > 0.5F) || resetEdge)
        [[unlikely]] {
        reset(args.sampleTime);
    }
    const bool guarded = guard_ > 0;
    guard_ -= guarded ? 1 : 0;
    if (phasor_) { processChannels<true>(channels, args, guarded); }
    else {
        processChannels<false>(channels, args, guarded);
    }
}

template <bool Phasor>
void Gmod::processChannels(int channels, const ProcessArgs& args, bool guarded) noexcept
{
    auto& driver = inputs[INPUT_DRIVER];
    auto& trigger = inputs[INPUT_TRIGGER];
    auto& out = outputs[OUTPUT_GATEOUT];
    out.setChannels(channels);
    const double elapsed = args.sampleTime;
    for (int c = 0; c < channels; ++c) {
        auto& channel = channels_[static_cast<std::size_t>(c)];
        const float drive = driver.getPolyVoltage(c);
        if constexpr (Phasor) {
            const double phase = static_cast<double>(drive) * 0.1;
            double moved = phase - channel.phase;
            moved -= std::round(moved);
            channel.phase = phase;
            channel.position += moved;
            channel.reverse = moved < 0.0 || (channel.reverse && moved == 0.0);
        }
        else {
            if (channel.driver.process(drive, helper::kSchmittLow, helper::kSchmittHigh) &&
                !guarded) [[unlikely]] {
                startCycle(channel, args);
            }
        }
        if (channel.trigger.process(trigger.getPolyVoltage(c), helper::kSchmittLow,
                                    helper::kSchmittHigh)) [[unlikely]] {
            request(c);
        }
        out.setVoltage(advanceGates(channel) ? 10.0F : 0.0F, c);
        if constexpr (!Phasor) {
            channel.position =
                std::min(channel.position + elapsed * channel.rate, channel.boundary - kHold);
        }
    }
}

bool Gmod::advanceGates(Channel& channel) noexcept
{
    bool high = false;
    int kept = 0;
    for (int i = 0; i < channel.gates; ++i) {
        Gate gate = channel.spans[static_cast<std::size_t>(i)];
        const double u = gate.reverse ? -channel.position : channel.position;
        const bool inside = gate.start <= u && u < gate.end;
        const bool waiting = !gate.active && u < gate.start && gate.reverse == channel.reverse;
        if (inside || waiting) {
            gate.active = inside;
            channel.spans[static_cast<std::size_t>(kept++)] = gate;
        }
        high = high || inside;
    }
    channel.gates = kept;
    return high;
}

void Gmod::startCycle(Channel& channel, const ProcessArgs& args) noexcept
{
    if (channel.lastEdgeFrame >= 0) {
        channel.rate =
            1.0 / (static_cast<double>(args.frame - channel.lastEdgeFrame) * args.sampleTime);
    }
    channel.lastEdgeFrame = args.frame;
    channel.position = channel.boundary;
    channel.boundary += 1.0;
}

void Gmod::request(int c) noexcept
{
    auto& channel = channels_[static_cast<std::size_t>(c)];
    if (!phasor_ && channel.rate == 0.0) { return; }
    if (clearOnTrigger) { channel.gates = 0; }
    const int lengthMul = helper::ratioCv(*this, PARAM_LENGTH_MUL, INPUT_LENGTH_MUL_CV, c).value();
    const int lengthDiv = helper::ratioCv(*this, PARAM_LENGTH_DIV, INPUT_LENGTH_DIV_CV, c).value();
    const int delayMul = helper::ratioCv(*this, PARAM_DLY_MUL, INPUT_DLY_MUL_CV, c).value();
    const int delayDiv = helper::ratioCv(*this, PARAM_DLY_DIV, INPUT_DLY_DIV_CV, c).value();
    if (phasor_ && delayMul * lengthDiv + lengthMul * delayDiv > delayDiv * lengthDiv) { return; }
    if (channel.gates == kMaxGates) { return; }
    const auto snap = static_cast<Snap>(std::lround(params[PARAM_SNAP].getValue()));
    const int grid = snap == Snap::Length ? lengthDiv : snap == Snap::Delay ? delayDiv : 0;
    const double u = channel.reverse ? -channel.position : channel.position;
    double start = u + static_cast<double>(delayMul) / delayDiv;
    if (grid > 0) { start = std::ceil(start * grid - kOnGrid) / grid; }
    start = u + helper::ratioCv(*this, PARAM_STRENGTH, INPUT_STRENGTH_CV, c).sum() * (start - u);
    channel.spans[static_cast<std::size_t>(channel.gates++)] = {
        start, start + static_cast<double>(lengthMul) / lengthDiv, channel.reverse, false};
}

void Gmod::restart(int c) noexcept
{
    auto& channel = channels_[static_cast<std::size_t>(c)];
    channel.gates = 0;
    channel.reverse = false;
    if (phasor_) {
        channel.phase = static_cast<double>(inputs[INPUT_DRIVER].getPolyVoltage(c)) * 0.1;
        channel.position = channel.phase;
        return;
    }
    channel.position = std::floor(channel.position);
    channel.boundary = channel.position + 1.0;
    channel.lastEdgeFrame = -1;
}

void Gmod::reset(float sampleTime) noexcept
{
    const bool remember = rememberSpeed;
    for (int c = 0; c < PORT_MAX_CHANNELS; ++c) {
        restart(c);
        if (!remember) { channels_[static_cast<std::size_t>(c)].rate = 0.0; }
    }
    guard_ = 1 + static_cast<int>(helper::kResetWindowSeconds / sampleTime);
}

void Gmod::changeMode(bool phasor) noexcept
{
    phasor_ = phasor;
    for (int c = 0; c < PORT_MAX_CHANNELS; ++c) {
        restart(c);
    }
}

void Gmod::adoptChannels(int channels) noexcept
{
    for (int c = activeChannels_; c < channels; ++c) {
        restart(c);
    }
    activeChannels_ = channels;
}

void Gmod::onUnBypass(const UnBypassEvent&)
{ forgetEdges(); }

void Gmod::onSampleRateChange(const SampleRateChangeEvent&)
{ forgetEdges(); }

void Gmod::forgetEdges() noexcept
{
    for (auto& channel : channels_) {
        channel.lastEdgeFrame = -1;
    }
}

json_t* Gmod::dataToJson()
{
    json_t* rootJ = json_object();
    json_object_set_new(rootJ, "clearOnTrigger", json_boolean(clearOnTrigger));
    json_object_set_new(rootJ, "rememberSpeed", json_boolean(rememberSpeed));
    json_t* rangesJ = json_array();
    for (int param : kRatioParams) {
        json_array_append_new(rangesJ, json_integer(helper::ratioRange(*getParamQuantity(param))));
    }
    json_object_set_new(rootJ, "ratioRanges", rangesJ);
    return rootJ;
}

void Gmod::dataFromJson(json_t* rootJ)
{
    restoreRatioRanges(rootJ);
    if (const json_t* clearJ = json_object_get(rootJ, "clearOnTrigger")) {
        clearOnTrigger = json_boolean_value(clearJ);
    }
    if (const json_t* rememberJ = json_object_get(rootJ, "rememberSpeed")) {
        rememberSpeed = json_boolean_value(rememberJ);
    }
}

void Gmod::restoreRatioRanges(json_t* rootJ)
{
    const json_t* rangesJ = json_object_get(rootJ, "ratioRanges");
    for (std::size_t i = 0; i < kRatioParams.size(); ++i) {
        const json_int_t size = json_integer_value(json_array_get(rangesJ, i));
        const bool valid =
            std::find(kRatioRanges.begin(), kRatioRanges.end(), size) != kRatioRanges.end();
        helper::setRatioRange(*getParamQuantity(kRatioParams[i]),
                              valid ? static_cast<int>(size) : kDefaultRatioRange);
    }
}

void Gmod::fromJson(json_t* rootJ)
{
    restoreRatioRanges(json_object_get(rootJ, "data"));
    Module::fromJson(rootJ);
}
