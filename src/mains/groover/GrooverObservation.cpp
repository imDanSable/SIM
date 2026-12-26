#include "GrooverObservation.hpp"

#include "../../helpers/CvIndicator.hpp"

#include <algorithm>
#include <bit>

namespace {

using groover::Params;

constexpr int kOwn = -1;

struct CvRoute {
    float Params::* real;
    int Params::* count;
    float low;
    float high;
    float GrooverObservation::Values::* playback = nullptr;
    int subx = kOwn;
};

constexpr std::array<CvRoute, GrooverObservation::kCvs> kCvRoutes{{
    {nullptr, nullptr, 0.0F, 1.0F, &GrooverObservation::Values::start},
    {nullptr, nullptr, 0.0F, 1.0F, &GrooverObservation::Values::length},
    {&Params::tupletDensity, nullptr, 0.0F, 1.0F},
    {&Params::ratchetDensity, nullptr, 0.0F, 1.0F},
    {&Params::density, nullptr, 0.0F, 1.0F},
    {&Params::ceiling, nullptr, 0.0F, 1.0F},
    {&Params::baseVelocity, nullptr, 0.0F, 10.0F},
    {&Params::velocityDepth, nullptr, -1.0F, 1.0F},
    {&Params::duration, nullptr, 0.0F, 1.0F},
    {&Params::durationSpread, nullptr, -1.0F, 1.0F},
    {&Params::swing, nullptr, -1.0F, 1.0F},
    {&Params::tupletRotation, nullptr, 0.0F, 1.0F},
    {&Params::ratchetRotation, nullptr, 0.0F, 1.0F},
    {&Params::densityRotation, nullptr, 0.0F, 1.0F},
    {&Params::velocityRotation, nullptr, 0.0F, 1.0F},
    {&Params::skip, nullptr, -1.0F, 1.0F},
    {&Params::randomRank, nullptr, 0.0F, 1.0F},
    {nullptr, &Params::beats, 1.0F, 16.0F, nullptr, SubX::INPUT_BEATS_CV},
    {nullptr, &Params::bars, 1.0F, 4.0F, nullptr, SubX::INPUT_BARS_CV},
    {nullptr, &Params::rate, 1.0F, 4.0F, nullptr, SubX::INPUT_RATE_CV},
    {nullptr, &Params::tupletCount, 2.0F, 7.0F, nullptr, SubX::INPUT_TUPLET_COUNT_CV},
    {nullptr, &Params::ratchetCount, 2.0F, 4.0F, nullptr, SubX::INPUT_RATCHET_COUNT_CV},
}};

float addCv(float value, float volts, const CvRoute& route) noexcept
{ return helper::addCv(value, volts, route.low, route.high); }

}  // namespace

void GrooverObservation::bindMembers(std::span<Connectable* const> left,
                                     std::span<Satellite* const> seated) noexcept
{
    subx_ = nullptr;
    choke_ = nullptr;
    for (Connectable* member : left) {
        if (member->identity() == NodeIdentity::SubX) { subx_ = static_cast<SubX*>(member); }
        else {
            choke_ = static_cast<GrooverChoke*>(member);
        }
    }
    cvConnected_ = {};
    grooverChannels_ = {};
    for (Satellite* satellite : seated) {
        grooverChannels_[static_cast<std::size_t>(satellite->seat())] =
            static_cast<GrooverChannel*>(satellite);
    }
    grooverChannelPatched_ = {};
}

void GrooverObservation::adoptConnections() noexcept
{
    const auto connected = [](Port& port) { return port.isConnected(); };
    const bool clocked = clock_;
    clock_ = connected(module_.inputs[INPUT_CLOCK]);
    reset_ = connected(module_.inputs[INPUT_RESET]);
    gate_ = connected(module_.outputs[OUTPUT_GATE]);
    velocity_ = connected(module_.outputs[OUTPUT_VELOCITY]);
    duration_ = connected(module_.outputs[OUTPUT_DURATION]);
    eoc_ = connected(module_.outputs[OUTPUT_EOC]);
    eob_ = connected(module_.outputs[OUTPUT_EOB]);
    grooverChannelPatched_ = {};
    for (int seat = 0; seat < kMaxVoices; ++seat) {
        const GrooverChannel* grooverChannel = grooverChannels_[static_cast<std::size_t>(seat)];
        const unsigned patched = grooverChannel != nullptr ? grooverChannel->connected() : 0U;
        for (std::size_t column = 0; column < grooverChannelPatched_.size(); ++column) {
            grooverChannelPatched_[column] |=
                static_cast<std::uint16_t>((patched >> column & 1U) << seat);
        }
    }
    for (std::size_t i = 0; i < kCvRoutes.size(); ++i) {
        const int subx = kCvRoutes[i].subx;
        cvConnected_[i] = subx == kOwn ? connected(module_.inputs[kFirstCv + static_cast<int>(i)])
                                       : subx_ != nullptr && subx_->connected(subx);
    }
    lanes_ =
        clock_ && clocked ? std::min(module_.inputs[INPUT_CLOCK].getChannels(), kMaxVoices) : 0;
}

GrooverObservation::Values GrooverObservation::resolve(int voice, bool bypassAll) const noexcept
{
    const auto knob = [this, at = voice * PARAMS_LEN](int id) {
        return module_.params[at + id].getValue();
    };
    const auto count = [&knob](int id) { return static_cast<int>(std::lround(knob(id))); };
    Values values;
    Params& p = values.params;
    p.groupingMode = module_.params[PARAM_GROUPING_MODE + voice].getValue() >= 0.5F
                         ? groover::GroupingMode::Scamp
                         : groover::GroupingMode::Barlow;
    p.beats = count(PARAM_BEATS);
    p.bars = count(PARAM_BARS);
    p.rate = count(PARAM_RATE);
    p.tupletCount = count(PARAM_TUPLET_COUNT);
    p.ratchetCount = count(PARAM_RATCHET_COUNT);
    p.ratchetHighest = knob(PARAM_RATCHET_HIGHEST) >= 0.5F;
    p.tupletSlots = static_cast<groover::TupletSlots>(count(PARAM_TUPLET_SLOTS));
    p.thinningPosition = static_cast<groover::ThinningPosition>(count(PARAM_THINNING_POSITION));
    p.variationRange = static_cast<groover::VariationRange>(count(PARAM_VARIATION_RANGE));
    for (std::size_t bit = 0; bit < kRankStageParams.size(); ++bit) {
        p.rankStages[bit] = knob(kRankStageParams[bit]) >= 0.5F;
    }
    p.tupletDensity = knob(PARAM_TUPLET);
    p.ratchetDensity = knob(PARAM_RATCHET);
    p.density = knob(PARAM_DENSITY);
    p.ceiling = knob(PARAM_CEILING);
    p.densityRotation = knob(PARAM_DENSITY_ROTATION);
    p.tupletRotation = knob(PARAM_TUPLET_ROTATION);
    p.ratchetRotation = knob(PARAM_RATCHET_ROTATION);
    p.velocityRotation = knob(PARAM_VELOCITY_ROTATION);
    p.baseVelocity = knob(PARAM_BASE_VELOCITY);
    p.velocityDepth = knob(PARAM_VELOCITY_DEPTH);
    p.duration = knob(PARAM_DURATION);
    p.durationSpread = knob(PARAM_DURATION_SPREAD);
    p.swing = knob(PARAM_SWING);
    const float mode = module_.params[PARAM_SWING_MODE + voice].getValue();
    const bool bypass = module_.params[PARAM_SWING_BYPASS + voice].getValue() >= 0.5F;
    p.skip = knob(PARAM_SKIP);
    p.randomRank = knob(PARAM_RANDOM_RANK);
    values.start = knob(PARAM_START);
    values.length = knob(PARAM_LENGTH);
    for (std::size_t i = 0; i < kCvRoutes.size(); ++i) {
        if (!cvConnected_[i]) { continue; }
        const CvRoute& route = kCvRoutes[i];
        const float volts = cvs_[i][static_cast<std::size_t>(voice)];
        if (route.count != nullptr) {
            int& count = values.params.*route.count;
            count = static_cast<int>(std::lround(addCv(static_cast<float>(count), volts, route)));
            continue;
        }
        float& value = route.real != nullptr ? values.params.*route.real : values.*route.playback;
        value = addCv(value, volts, route);
    }
    if (bypass || bypassAll) {
        values.swingBypass = bypassAll ? Bypass::All : Bypass::Channel;
        p.swing = 0.0F;
    }
    if (p.swing != 0.0F) { p.swingMode = static_cast<groover::SwingMode>(std::lround(mode)); }
    return values;
}

void GrooverObservation::acquire(int voice) noexcept
{
    for (std::size_t i = 0; i < kCvRoutes.size(); ++i) {
        if (!cvConnected_[i]) { continue; }
        const int subx = kCvRoutes[i].subx;
        cvs_[i][static_cast<std::size_t>(voice)] =
            subx == kOwn ? module_.inputs[kFirstCv + static_cast<int>(i)].getPolyVoltage(
                               static_cast<std::uint8_t>(voice))
                         : subx_->voltage(subx, voice);
    }
}

helper::VoiceMask GrooverObservation::silencedVoices(int voices) const noexcept
{
    helper::VoiceMask soloed;
    helper::VoiceMask muted;
    for (int v = 0; v < voices; ++v) {
        if (module_.params[PARAM_SOLO + v].getValue() >= 0.5F) {
            soloed |= helper::VoiceMask::of(v);
        }
        if (module_.params[PARAM_MUTE + v].getValue() >= 0.5F) {
            muted |= helper::VoiceMask::of(v);
        }
    }
    return soloed.any() ? ~soloed : muted;
}

std::optional<float> GrooverObservation::withCv(float value, int input, int voice) const noexcept
{
    const auto row = static_cast<std::size_t>(input - kFirstCv);
    const bool connected = cvConnected_[row];
    if (!connected) { return std::nullopt; }
    return addCv(value, cvs_[row][static_cast<std::size_t>(voice)], kCvRoutes[row]);
}

void GrooverObservation::publishChannels(int voices, helper::VoiceMask gates) noexcept
{
    const auto channels = [voices](Output& output) { output.setChannels(voices); };
    if (velocity_) { channels(module_.outputs[OUTPUT_VELOCITY]); }
    if (duration_) { channels(module_.outputs[OUTPUT_DURATION]); }
    for (int column = 0; column < GrooverChannel::OUTPUTS_LEN; ++column) {
        for (unsigned rest = grooverChannelPatched_[static_cast<std::size_t>(column)]; rest != 0;
             rest &= rest - 1U) {
            const int seat = std::countr_zero(rest);
            grooverChannels_[static_cast<std::size_t>(seat)]->outputs[column].setChannels(1);
            if (seat >= voices) { publishRow(column, seat, 0.0F); }
        }
    }
    if (eoc_) { channels(module_.outputs[OUTPUT_EOC]); }
    if (eob_) { channels(module_.outputs[OUTPUT_EOB]); }
    if (gate_) { channels(module_.outputs[OUTPUT_GATE]); }
    for (int voice = 0; voice < voices; ++voice) {
        publishGate(voice, gates.has(voice));
    }
}
