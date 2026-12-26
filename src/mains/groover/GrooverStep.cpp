#include "Groover.hpp"

#include <algorithm>
#include <cmath>

void Groover::adoptStructure() noexcept
{
    observation_.adoptConnections();
    if (!observation_.clockConnected()) {
        forgetEdges();
        gates_ = {};
    }
    const int menu = polyphony;
    int voices = std::max(voiceCount_, 1);
    if (menu != kFollowClock) { voices = std::clamp(menu, 1, kMaxVoices); }
    else if (observation_.lanes() > 0) {
        voices = observation_.lanes();
    }
    for (int v = voiceCount_; v < voices; ++v) {
        Voice& voice = voices_[static_cast<std::size_t>(v)];
        voice.loopBeat = -1;
        voice.beats = voices_[0].beats;
        voice.clockEdgeAt = -1;
        voice.beatPeriod = 0.0F;
        voice.playing = kUnmade;
        adopted_[static_cast<std::size_t>(v)].publish(kUnmade);
    }
    voiceCount_ = voices;
    pending_ &= helper::VoiceMask::first(voices);
    gates_ &= helper::VoiceMask::first(voices);
    fading_ &= helper::VoiceMask::first(observation_.chokes() ? voices : 0);
    observation_.publishChannels(voices, gates_);
}

Groover::Values Groover::resolve(int v) const noexcept
{ return resolve(v, groupingWithPreview(v).bar, observation_.swingBypassAll()); }

Groover::Values Groover::resolve(int v,
                                 const groover::ScampBar& entered,
                                 bool bypassAll) const noexcept
{
    Values values = observation_.resolve(v, bypassAll);
    groover::Params& p = values.params;
    p.fitGrouping(entered);
    if (p.randomRank > 0.0F && p.rankStages.any()) {
        p.rankOperator = rankOperator;
        p.rankSeed = voices_[static_cast<std::size_t>(v)].rankSeed;
    }
    else {
        p.randomRank = 0.0F;
        p.rankStages = {};
    }
    return values;
}

void Groover::forgetEdges() noexcept
{
    for (auto& voice : voices_) {
        voice.clockEdgeAt = -1;
    }
}

void Groover::measurePeriods(helper::VoiceMask edges) noexcept
{
    for (const int v : edges) {
        Voice& voice = voices_[static_cast<std::size_t>(v)];
        if (voice.clockEdgeAt >= 0) {
            voice.beatPeriod = static_cast<float>(now_ - voice.clockEdgeAt);
        }
        voice.clockEdgeAt = now_;
    }
}

void Groover::enterBeats(helper::VoiceMask beatEntries, helper::VoiceMask restarts) noexcept
{
    const bool eoc = observation_.eocPatched();
    const bool eob = observation_.eobPatched();
    const bool syncPattern = syncUpdate == SyncUpdate::Pattern;
    const bool restartAtPattern = playSync;
    bool tookShared = false;
    bool bypassAll = false;
    silencedVoices_ = observation_.silencedVoices(voiceCount_);
    for (const int v : beatEntries) {
        Voice& voice = voices_[static_cast<std::size_t>(v)];
        const bool restart = restarts.has(v) || voice.loopBeat < 0;
        voice.beats = restarts.has(v) ? 0 : voice.beats + 1;
        voice.gateEnd = restart ? 0.0F : voice.gateEnd - 1.0F;
        voice.loopBeat = restart ? 0 : voice.loop.beat(voice.beats, restartAtPattern);
        const int counted = voice.beats % voice.loop.patternLength;
        voice.beatAt = now_;
        due_ = now_;
        if (eoc) { observation_.publishEoc(v, !restart && counted == 0 ? 10.0F : 0.0F); }
        if (eob) {
            observation_.publishEob(v, !restart && counted % voice.beatsPerBar == 0 ? 10.0F : 0.0F);
        }
        if (!syncPattern || voice.loopBeat == 0) {
            if (!tookShared) {
                groupingIntent_.take();
                bypassAll = observation_.swingBypassAll();
                tookShared = true;
            }
            observation_.acquire(v);
            Values values =
                resolve(v, groupingIntent_.value()[static_cast<std::size_t>(v)], bypassAll);
            voice.wantedLoop =
                values.fitLoop(voice.beats, restartAtPattern, voice.beatPeriod > 0.0F);
            const int step = voice.wantedLoop.beat(voice.beats, restartAtPattern);
            if (restart || step == 0) {
                voice.loopIndex = restart ? 0 : voice.loopIndex + 1;
                const bool active = values.params.randomRank > 0.0F;
                const RankReroll reroll = rankReroll;
                voice.rankSeed =
                    active && reroll == RankReroll::Fresh
                        ? random::u32()
                        : static_cast<std::uint32_t>(v) +
                              kMaxVoices * (reroll == RankReroll::Frozen ? 0U : voice.loopIndex);
                if (active) { values.params.rankSeed = voice.rankSeed; }
            }
            else if (voice.wantedLoop == voice.loop) {
                values.params.finishPair(voice.playing, voice.loop, step);
            }
            if (values.params == voice.playing) {
                pending_ = pending_.without(helper::VoiceMask::of(v));
                fit(v);
            }
            else {
                voice.wanted = values.params;
                pending_ |= helper::VoiceMask::of(v);
            }
        }
        else if (!pending_.has(v)) {
            seek(v);
        }
    }
}

void Groover::composeQueued() noexcept
{
    int budget = kComposeBudget;
    for (const int v : pending_) {
        if (budget-- == 0) { break; }
        Voice& voice = voices_[static_cast<std::size_t>(v)];
        groover::compose(voice.wanted, scratch_, voice.pattern);
        voice.playing = voice.wanted;
        pending_ = pending_.without(helper::VoiceMask::of(v));
        voice.skipped = {};
        adopted_[static_cast<std::size_t>(v)].publish(voice.playing);
        voice.loop.length = 0;
        due_ = now_;
        fit(v);
    }
    if (pending_.any() && observation_.chokes()) { due_ = now_ + 1; }
}

void Groover::fit(int v) noexcept
{
    Voice& voice = voices_[static_cast<std::size_t>(v)];
    const groover::Loop& loop = voice.wantedLoop;
    const bool refit = loop.first != voice.loop.first || loop.length != voice.loop.length;
    voice.loop = loop;
    voice.beatsPerBar = voice.playing.beats;
    if (refit) { voice.skipAllowance = groover::skipAllowance(voice.pattern, voice.loop.bounds()); }
    voice.loopBeat = voice.loop.beat(voice.beats, playSync);
    if (voice.loopBeat == 0) {
        voice.skips = 0;
        voice.skipped = {};
    }
    seek(v);
}

void Groover::seek(int v) noexcept
{
    Voice& voice = voices_[static_cast<std::size_t>(v)];
    const groover::Pattern& pattern = voice.pattern;
    voice.patternBeat = voice.loop.at(voice.loopBeat);
    observation_.publishStep(v, voice.loopBeat, voice.loop.length, voice.loop.patternLength);
    const float from = groover::beforeBeat(voice.patternBeat, voice.loop.patternLength);
    const auto* begin = pattern.start.data();
    voice.cursor = static_cast<int>(
        std::partition_point(begin, begin + pattern.count, [from](float s) { return s < from; }) -
        begin);
}

[[gnu::always_inline]] inline Groover::Ring Groover::sound(int v, Voice& voice, int slot) noexcept
{
    const groover::Pattern& p = voice.pattern;
    const auto j = static_cast<std::size_t>(slot);
    const float velocity = p.velocity[j];
    observation_.publishVelocity(v, velocity);
    const float duration = p.duration[j];
    observation_.publishDuration(v, duration);
    ++voice.starts[j];
    voice.gateAt = now_;
    if (voice.beatPeriod > 0.0F) {
        voice.gateEnd = p.end[j] * static_cast<float>(voice.loop.patternLength) -
                        static_cast<float>(voice.patternBeat);
    }
    return {velocity, duration};
}

template <bool kChokes>
[[gnu::noinline]] void Groover::startSlot(int v, Voice& voice, int slot) noexcept
{
    const groover::Pattern& p = voice.pattern;
    const auto j = static_cast<std::size_t>(slot);
    if (!p.on[j]) { return; }
    if (p.playProbability[j] < 1.0F && voice.skips < voice.skipAllowance &&
        random::uniform() >= p.playProbability[j]) {
        ++voice.skips;
        voice.skipped[j >> 6U] |= std::uint64_t{1} << (j & 63U);
        return;
    }
    if (silencedVoices_.has(v)) { return; }
    if constexpr (kChokes) {
        struck_ |= helper::VoiceMask::of(v);
        struckSlots_[static_cast<std::size_t>(v)] = slot;
    }
    else {
        sound(v, voice, slot);
    }
}

[[gnu::noinline]] float Groover::position(const Voice& voice, std::int64_t elapsed) noexcept
{
    return voice.beatPeriod > 0.0F
               ? (std::min(static_cast<float>(elapsed), voice.beatPeriod - 1.0F) + 0.5F) /
                     voice.beatPeriod
               : groover::kOnBeat;
}

std::int64_t Groover::reach(const Voice& voice, float x) noexcept
{
    if (position(voice, kNever) < x) { return kNever; }
    auto elapsed = static_cast<std::int64_t>(std::ceil(x * voice.beatPeriod - 0.5F));
    while (position(voice, elapsed - 1) >= x) {
        --elapsed;
    }
    while (position(voice, elapsed) < x) {
        ++elapsed;
    }
    return voice.beatAt + elapsed;
}

template <bool kChokes>
[[gnu::noinline]] bool Groover::play(int v) noexcept
{
    Voice& voice = voices_[static_cast<std::size_t>(v)];
    if (voice.loopBeat < 0) { return false; }
    const float at = position(voice, now_ - voice.beatAt);
    if (!pending_.has(v)) {
        const groover::Pattern& p = voice.pattern;
        const auto patternBeats = static_cast<float>(voice.loop.patternLength);
        const auto beat = static_cast<float>(voice.patternBeat);
        while (voice.cursor < p.count) {
            const float start =
                p.start[static_cast<std::size_t>(voice.cursor)] * patternBeats - beat;
            if (start > at) {
                due_ = std::min(due_, reach(voice, start));
                break;
            }
            startSlot<kChokes>(v, voice, voice.cursor++);
        }
    }
    const bool started = voice.gateAt == now_;
    const bool high = started || at < voice.gateEnd;
    if (high) { due_ = std::min(due_, started ? now_ + 1 : reach(voice, voice.gateEnd)); }
    return high;
}

helper::VoiceMask Groover::choke(helper::VoiceMask high) noexcept
{
    helper::VoiceMask choked;
    for (const int v : struck_) {
        if (!choked.has(v)) { choked |= observation_.chokeTargets(v); }
    }
    choked &= helper::VoiceMask::first(voiceCount_);
    const auto sounding = struck_.without(choked);
    struck_ = {};
    for (const int v : sounding) {
        const auto i = static_cast<std::size_t>(v);
        rings_[i] = sound(v, voices_[i], struckSlots_[i]);
    }
    if (sounding.any()) { due_ = now_ + 1; }
    for (const int v : choked) {
        voices_[static_cast<std::size_t>(v)].gateEnd = 0.0F;
    }
    if (choked.any()) { fadeStep_ = observation_.fadeStep(); }
    fading_ = (fading_ | choked).without(sounding);
    voicesDue_ = due_;
    fade();
    return (high | sounding).without(choked);
}

void Groover::fade() noexcept
{
    const auto fall = [step = fadeStep_](float& volts) {
        if (volts <= 0.0F) { return false; }
        volts = std::max(volts - step, 0.0F);
        return true;
    };
    for (const int v : fading_) {
        Ring& ring = rings_[static_cast<std::size_t>(v)];
        if (fall(ring.velocity)) { observation_.publishVelocity(v, ring.velocity); }
        if (fall(ring.duration)) { observation_.publishDuration(v, ring.duration); }
        if (ring.velocity <= 0.0F && ring.duration <= 0.0F) {
            fading_ = fading_.without(helper::VoiceMask::of(v));
        }
    }
    due_ = fading_.any() ? kFading : voicesDue_;
}

void Groover::playDue() noexcept
{
    if (!observation_.chokes()) { playVoices<false>(); }
    else if (due_ == kFading && now_ < voicesDue_) {
        fade();
    }
    else {
        playVoices<true>();
    }
}

template <bool kChokes>
void Groover::playVoices() noexcept
{
    due_ = kNever;
    helper::VoiceMask high;
    for (int v = 0; v < voiceCount_; ++v) {
        if (play<kChokes>(v)) { high |= helper::VoiceMask::of(v); }
    }
    if constexpr (kChokes) { high = choke(high); }
    const auto moved = high ^ gates_;
    gates_ = high;
    for (const int v : moved) {
        observation_.publishGate(v, high.has(v));
    }
}
