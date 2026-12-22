#include "Vary.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace {

constexpr float kTempoOctaves = 4.087462841250339F;
constexpr float kTriggerSeconds = 1e-3F;
constexpr float kSpeedSlewHz = 50.0F;

struct Range {
    float min;
    float span;

    explicit Range(const Module& vary) noexcept
        : min(vary.params[Vary::PARAM_MIN].value), span(vary.params[Vary::PARAM_MAX].value - min)
    {
    }
    [[nodiscard]] float volts(float position) const noexcept
    { return min + position * span; }
};

bool picked(int at, int length, int quota, int& pick, float draw) noexcept
{
    if (quota == 0) { return false; }
    const int slice = ((at + 1) * quota - 1) / length;
    const int start = slice * length / quota;
    if (at == start) {
        const int end = (slice + 1) * length / quota;
        pick = start + static_cast<int>(draw * static_cast<float>(end - start));
    }
    return at == pick;
}

int nextStep(int at, int length) noexcept
{ return at + 1 < length ? at + 1 : 0; }

}  // namespace

std::string Vary::ChangesQuantity::getString()
{
    const auto& vary = *static_cast<const Vary*>(module);
    const int channels =
        count(vary.params[PARAM_CHANNELS].value, vary.inputs[INPUT_CHANNELS_CV].voltages[0]);
    PerChannel<int> lengths;
    const int total = vary.loopLengths(channels, lengths);
    return ParamQuantity::getString() + " (" + std::to_string(vary.changes(total)) + " of " +
           std::to_string(total) + " possible changes per cycle)";
}

int Vary::loopLengths(int channels, PerChannel<int>& lengths) const noexcept
{
    const float knob = params[PARAM_STEPS].value;
    const Cv cv = jack(INPUT_STEPS_CV);
    int total = 0;
    for (int c = 0; c < channels; ++c) {
        const auto lane = static_cast<std::size_t>(c);
        lengths[lane] = count(knob, cv.at(c));
        total += lengths[lane];
    }
    return total;
}

Vary::Share Vary::share(const PerChannel<int>& lengths, int changes) const noexcept
{
    std::array<int, kSteps + 1> full{};
    std::uint32_t levels = 0;
    for (int c = 0; c < channels_; ++c) {
        const int length = lengths[static_cast<std::size_t>(c)];
        ++full[static_cast<std::size_t>(length)];
        levels |= 1U << length;
    }
    int rounds = 0;
    for (int open = channels_; levels != 0; levels &= levels - 1U) {
        const int level = std::countr_zero(levels);
        const int fit = std::min(level - rounds, changes / open);
        rounds += fit;
        changes -= fit * open;
        if (rounds < level) { break; }
        open -= full[static_cast<std::size_t>(level)];
    }
    std::uint32_t extra = 0;
    for (std::size_t k = 0; changes > 0; ++k) {
        const int c = order_[k];
        if (c < channels_ && lengths[static_cast<std::size_t>(c)] > rounds) {
            extra |= 1U << c;
            --changes;
        }
    }
    return {rounds, extra};
}

void Vary::shuffle(rack::random::Xoroshiro128Plus& generator) noexcept
{
    for (std::size_t n = kChannels - 1; n > 0; --n) {
        const float draw = unit(generator());
        std::swap(order_[n], order_[static_cast<std::size_t>(draw * static_cast<float>(n + 1))]);
    }
}

void Vary::resetLoops() noexcept
{
    for (std::size_t c = 0; c < kChannels; ++c) {
        for (float& position : loops_[c]) {
            position = unit(random_());
        }
        falling_[c] = static_cast<std::uint32_t>(random_());
    }
    ticked_.fill(kNever);
}

void Vary::restart() noexcept
{
    resetLoops();
    playhead_.fill(0);
    phase_ = 0;
    play(0, channels_);
    ticked_.fill(controlCounter_);
}

void Vary::control() noexcept
{
    const float tempo = params[PARAM_TEMPO].value;
    if (tempo != tunedTempo_) {
        tunedTempo_ = tempo;
        tune();
    }
    amountKnob_ = params[PARAM_GLIDE].value;
    watching_ = inputs[INPUT_RESET].channels + inputs[INPUT_CHANNELS_CV].channels +
                    outputs[OUTPUT_TRIG].channels >
                0;
    resize();
    sample();
}

bool Vary::watch() noexcept
{
    if (inputs[INPUT_CHANNELS_CV].voltages[0] != channelsCv_) { resize(); }
    if (reset_.edge(inputs[INPUT_RESET])) { restart(); }
    auto& trig = outputs[OUTPUT_TRIG];
    for (std::size_t c = 0; c < trig.channels; ++c) {
        if (static_cast<std::int32_t>(low_[c] - controlCounter_) <= 0) { trig.voltages[c] = 0.0F; }
    }
    return reset_.inhibited(sampleTime_);
}

void Vary::fire(std::uint32_t due) noexcept
{
    const auto low = controlCounter_ + static_cast<std::uint32_t>(kTriggerSeconds / sampleTime_);
    forEach(due, [&](int c) {
        outputs[OUTPUT_TRIG].voltages[c] = 10.0F;
        low_[static_cast<std::size_t>(c)] = low;
    });
}

void Vary::resize() noexcept
{
    channelsCv_ = inputs[INPUT_CHANNELS_CV].voltages[0];
    const int channels = count(params[PARAM_CHANNELS].value, channelsCv_);
    outputs[OUTPUT_MAIN].setChannels(channels);
    outputs[OUTPUT_TRIG].setChannels(channels);
    if (channels > channels_) {
        const bool mono = inputs[INPUT_TRIGGER].channels <= 1;
        if (mono) {
            std::fill(playhead_.begin() + channels_, playhead_.begin() + channels, playhead_[0]);
        }
        std::fill(ticked_.begin() + channels_, ticked_.begin() + channels,
                  mono ? ticked_[0] : kNever);
        play(channels_, channels);
    }
    channels_ = channels;
}

void Vary::play(int first, int end) noexcept
{
    const Range range(*this);
    for (int c = first; c < end; ++c) {
        const auto lane = static_cast<std::size_t>(c);
        target_[lane] = range.volts(loops_[lane][static_cast<std::size_t>(playhead_[lane])]);
        outputs[OUTPUT_MAIN].voltages[c] = target_[lane];
        clearGlides(lane);
    }
}

void Vary::onSampleRateChange(const SampleRateChangeEvent& event)
{
    Module::onSampleRateChange(event);
    sampleTime_ = event.sampleTime;
    tune();
}

void Vary::onReset(const ResetEvent& event)
{
    Module::onReset(event);
    resetLoops();
}

void Vary::tune() noexcept
{
    const float hz = rack::dsp::exp2_taylor5(kTempoOctaves * tunedTempo_) - 1.0F;
    increment_ = static_cast<std::uint32_t>(hz * sampleTime_ * 0x1p32F);
}

void Vary::retarget(std::size_t lane, float delta, float amount, float interval) noexcept
{
    const bool moving = glides_.front().remaining[lane] > 0;
    if (!moving && delta == 0.0F) { return; }
    amount_[lane] = amount;
    interval_[lane] = interval;
    pace_[lane] = pace(amount, interval);
    if (!moving) { speed_[lane] = pace_[lane]; }
    if (delta == 0.0F) { return; }
    for (std::size_t k = kGlides - 1; k > 0; --k) {
        glides_[k].remaining[lane] = glides_[k - 1].remaining[lane];
        glides_[k].delta[lane] = glides_[k - 1].delta[lane];
    }
    glides_.front().remaining[lane] = kPhase;
    glides_.front().delta[lane] = delta;
    while (depth_ < kGlides && glides_[static_cast<std::size_t>(depth_)].remaining[lane] > 0) {
        ++depth_;
    }
}

void Vary::clearGlides(std::size_t lane) noexcept
{
    for (auto& glide : glides_) {
        glide.remaining[lane] = 0;
    }
}

void Vary::retime(Cv amountCv, int channels) noexcept
{
    for (int c = 0; c < channels; ++c) {
        const auto lane = static_cast<std::size_t>(c);
        const float raw = amountKnob_ + kPerVolt * amountCv.at(c);
        const float amount = std::clamp(raw, 0.0F, 1.0F);
        if (glides_.front().remaining[lane] > 0 &&
            amount != std::clamp(amount_[lane], 0.0F, 1.0F)) {
            pace_[lane] = pace(amount, interval_[lane]);
        }
        amount_[lane] = raw;
    }
}

void Vary::glide() noexcept
{
    const auto channels = static_cast<std::size_t>(channels_);
    const float slew = kSpeedSlewHz * sampleTime_;
    float* __restrict volts = outputs[OUTPUT_MAIN].voltages;
    const Cv amountCv = jack(INPUT_GLIDE_CV);
    bool moved = false;
    for (std::size_t c = 0; c < channels; ++c) {
        moved |= amountKnob_ + kPerVolt * amountCv.at(static_cast<int>(c)) != amount_[c];
    }
    if (moved) [[unlikely]] { retime(amountCv, channels_); }
    for (std::size_t c = 0; c < channels; ++c) {
        speed_[c] += (pace_[c] - speed_[c]) * slew;
        volts[c] = target_[c];
    }
    std::int32_t unfinished = 0;
    for (std::size_t k = 0; k < static_cast<std::size_t>(depth_); ++k) {
        auto& [remaining, delta] = glides_[k];
        unfinished = 0;
        for (std::size_t c = 0; c < channels; ++c) {
            remaining[c] = std::max(remaining[c] - static_cast<std::int32_t>(speed_[c]), 0);
            unfinished |= remaining[c];
            const float u = static_cast<float>(remaining[c]) * (1.0F / kPhase);
            const float done = 1.0F - u;
            volts[c] -= delta[c] * (u * u * u * (1.0F + done * (3.0F + 6.0F * done)));
        }
    }
    if (unfinished == 0) { --depth_; }
}

void Vary::step(std::uint32_t due) noexcept
{
    due &= (1U << channels_) - 1U;
    const float jumpKnob = params[PARAM_JUMP].value;
    const float inertiaKnob = params[PARAM_INERTIA].value;
    const Range range(*this);
    const Cv jumpCv = jack(INPUT_JUMP_CV);
    const Cv inertiaCv = jack(INPUT_INERTIA_CV);
    const Cv glideCv = jack(INPUT_GLIDE_CV);
    auto generator = random_;
    PerChannel<int> lengths;
    const int total = loopLengths(channels_, lengths);
    if ((due & 1U) != 0 && nextStep(playhead_[0], lengths[0]) == 0) { shuffle(generator); }
    const Share split = share(lengths, changes(total));
    const auto now = controlCounter_;
    forEach(due, [&](int c) {
        const auto lane = static_cast<std::size_t>(c);
        const auto interval = static_cast<float>(now - ticked_[lane]);
        ticked_[lane] = now;
        const int at = nextStep(playhead_[lane], lengths[lane]);
        playhead_[lane] = at;
        if (at == 0) { extra_[lane] = static_cast<int>((split.extra >> c) & 1U); }
        const int quota = split.rounds + extra_[lane];
        const float jump = shareWithCv(jumpKnob, jumpCv.at(c));
        const float inertia = shareWithCv(inertiaKnob, inertiaCv.at(c));
        const std::uint64_t random = generator();
        const bool changed = picked(at, lengths[lane], quota, pick_[lane], unit(random));
        const bool turn = changed && unit(random << 48) < 0.5F * (1.0F - inertia);
        const float size = changed ? jump * unit(random << 24) : 0.0F;
        std::uint32_t& falling = falling_[lane];
        const bool down = (((falling >> at) & 1U) != 0U) != turn;
        float& position = loops_[lane][static_cast<std::size_t>(at)];
        const float raw = position + size * static_cast<float>(1 - 2 * static_cast<int>(down));
        const float moved = std::fabs(raw);
        position = std::min(moved, 2.0F - moved);
        falling ^= static_cast<std::uint32_t>(turn != (raw < 0.0F || raw > 1.0F)) << at;
        const float volts = range.volts(position);
        const float amount = amountKnob_ + kPerVolt * glideCv.at(c);
        if (amount > 0.0F && amount * interval >= 1.0F) [[unlikely]] {
            retarget(lane, volts - target_[lane], amount, interval);
        }
        else {
            if (depth_ > 0) [[unlikely]] { clearGlides(lane); }
            outputs[OUTPUT_MAIN].voltages[c] = volts;
        }
        target_[lane] = volts;
    });
    random_ = generator;
    if (outputs[OUTPUT_TRIG].channels > 0) { fire(due); }
}

json_t* Vary::dataToJson()
{
    json_t* loopsJ = json_array();
    for (const auto& loop : loops_) {
        for (const float position : loop) {
            json_array_append_new(loopsJ, json_real(position));
        }
    }
    json_t* rootJ = json_object();
    json_object_set_new(rootJ, "drift", loopsJ);
    return rootJ;
}

void Vary::dataFromJson(json_t* rootJ)
{
    const json_t* loopsJ = json_object_get(rootJ, "drift");
    std::size_t index = 0;
    for (auto& loop : loops_) {
        for (float& position : loop) {
            position = std::clamp(
                static_cast<float>(json_number_value(json_array_get(loopsJ, index++))), 0.0F, 1.0F);
        }
    }
}
