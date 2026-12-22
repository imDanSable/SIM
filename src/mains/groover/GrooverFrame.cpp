#include "GrooverFrame.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <limits>
#include <utility>

namespace groover {

namespace {

void strikeSkips(Groover::SkipMask& struck,
                 const Groover::SkipMask& skipped,
                 int from,
                 int to,
                 int count)
{
    if (count <= 0) { return; }
    for (int slot = from % count; slot != to % count; slot = (slot + 1) % count) {
        auto& word = struck[static_cast<std::size_t>(slot >> 6)];
        const std::uint64_t bit = std::uint64_t{1} << (slot & 63);
        word = Groover::skipped(skipped, slot) ? word | bit : word & ~bit;
    }
    for (std::size_t w = 0; w < struck.size(); ++w) {
        struck[w] |= skipped[w];
    }
}

std::string share(int x, int y, bool brief, const char* what, const char* of = "of")
{
    if (y <= 0) { return {}; }
    const std::string count = std::to_string(x) + " of " + std::to_string(y);
    return brief ? count : std::to_string(x) + " " + of + " " + std::to_string(y) + " " + what;
}

const char* pairUnit(const Params& p, Groover::ClockNote note)
{
    constexpr std::array kFractions{"Beats", "Half beats", "Quarter beats"};
    constexpr std::array kNames{"Halves", "Quarters", "Eighths", "Sixteenths", "Thirty-seconds"};
    const auto division = static_cast<std::size_t>(static_cast<int>(p.swingMode) + 1);
    return p.rate == 3 ? kFractions[division] : kNames[static_cast<std::size_t>(note) + division];
}

std::string swingTiming(const DisplayFrame& frame)
{
    const auto& built = frame.drawn();
    const Params& p = built.params;
    if (built.pattern.count == 0) { return {}; }
    if (frame.swingBypass == GrooverObservation::Bypass::All) { return "Bypass all"; }
    if (frame.swingBypass == GrooverObservation::Bypass::Channel) { return "Bypassed"; }
    if (p.swing == 0.0F) { return "Straight"; }
    const auto bounds = frame.nextLoop.bounds();
    int early = 0;
    int late = 0;
    float furthest = 0.0F;
    forEachOnset(built, [&](std::size_t slot, float straight, float start, float) {
        if (!built.pattern.on[slot] || !bounds.contains(start)) { return; }
        if (start < straight) { ++early; }
        if (start > straight) { ++late; }
        furthest = std::max(furthest, std::abs(start - straight));
    });
    if (early + late == 0) { return "All starts remain straight"; }
    if (p.swingMode <= SwingMode::QuarterBeat) {
        const float first = 50.0F + 25.0F * p.swing;
        const char* unit = pairUnit(p, frame.clockNote);
        if (std::lround(100.0F * p.swing) == 67) {
            return rack::string::f("%s · Triplet feel", unit);
        }
        return rack::string::f("%s · %.3g:%.3g", unit, first, 100.0F - first);
    }
    if (p.swingMode == SwingMode::Rank && frame.beatMs > 0.0F) {
        const float ms = furthest * static_cast<float>(p.bars * p.beats) * frame.beatMs;
        return rack::string::f("Up to %.1f ms %s", ms, early > 0 ? "early" : "late");
    }
    if (early && late) { return rack::string::f("%d early · %d late", early, late); }
    return rack::string::f("%d %s %s", early + late, early + late == 1 ? "start" : "starts",
                           early ? "early" : "delayed");
}

}  // namespace

std::string DisplayFrame::liveCount(int param, bool brief) const
{
    if (!shown || param / Groover::PARAMS_LEN != channel) { return {}; }
    const Marks& marks = drawn().marks;
    switch (param % Groover::PARAMS_LEN) {
        case Groover::PARAM_SWING: return swingTiming(*this);
        case Groover::PARAM_DENSITY: {
            static const char* const lists[] = {"base pulses play", "slots play, pre-ratcheting",
                                                "slots play"};
            return share(marks.densitySelectedCount, marks.densityListCount, brief,
                         lists[static_cast<std::size_t>(drawn().params.thinningPosition)]);
        }
        case Groover::PARAM_CEILING: {
            const int kept = marks.densitySelectedCount;
            if (kept == 0) { return {}; }
            const int top = marks.densityListCount - 1 - marks.densityOffset;
            if (brief) {
                return "top rank " + std::to_string(top) + " of " +
                       std::to_string(marks.densityListCount - 1);
            }
            const std::string of = " of 0–" + std::to_string(marks.densityListCount - 1);
            return kept == 1 ? "rank " + std::to_string(top) + of + " plays"
                             : "ranks " + std::to_string(top - kept + 1) + "–" +
                                   std::to_string(top) + of + " play";
        }
        case Groover::PARAM_TUPLET:
            return share(marks.tupletCount, marks.pulseGroupCount, brief, "pulse groups");
        case Groover::PARAM_RATCHET:
            return share(marks.ratchetCount, marks.ratchetCandidateCount, brief, "eligible slots");
        case Groover::PARAM_START:
            return nextLoop.patternLength > 0
                       ? (brief ? "beat " : "from beat ") + std::to_string(nextLoop.first + 1) +
                             " of " + std::to_string(nextLoop.patternLength)
                       : std::string();
        case Groover::PARAM_LENGTH:
            return share(nextLoop.length, nextLoop.patternLength, brief, "beats");
        case Groover::PARAM_SKIP: {
            const std::string count = share(skips, skipAllowance, brief, "allowed skips");
            return brief && !count.empty() ? count + " skips" : count;
        }
        default: return {};
    }
}

bool DisplayFrame::Built::build(const Params& wanted,
                                Scratch& scratch,
                                bool withDurations,
                                std::optional<Loop> collated,
                                Groover::ClockNote note,
                                bool withScore)
{
    const bool sameScore =
        withScore == engraved &&
        (!engraved || (withDurations == durations && collated == rests && note == clockNote));
    if (wanted == params && sameScore) { return false; }
    params = wanted;
    engraved = withScore;
    durations = withDurations;
    rests = collated;
    clockNote = note;
    pattern.count = 0;
    score.eventCount = score.tupletCount = 0;
    if (wanted.beats > 0) {
        compose(wanted, scratch, pattern);
        tree = scratch.tree;
        if (engraved) {
            engrave(wanted, scratch, pattern, rests, score, static_cast<int>(clockNote));
            if (durations) { applyDurations(pattern, score, rests.has_value()); }
        }
    }
    mark(scratch, pattern, marks);
    return true;
}

DisplayFrame::Input displayInput(Groover& module, int channel)
{
    Groover::Values next = module.resolve(channel);
    const auto voice = module.displayVoice(channel);
    const bool playSync = module.playSync;
    const Loop loop =
        next.fitLoop(voice.beats, playSync, voice.loopBeat < 0 || voice.beatPeriod > 0.0F);
    return {.channel = channel,
            .voices = module.displayVoices(),
            .adopted = module.takeAdoptedParams(channel),
            .playing = module.adoptedParams(channel),
            .next = next.params,
            .nextLoop = loop,
            .swingBypass = next.swingBypass,
            .voice = voice,
            .skipped = module.displaySkipped(channel),
            .starts = module.displayStarts(channel),
            .gates = module.displayGates(),
            .clockNote = module.clockNote,
            .durations = module.displays(Groover::DisplayFeature::ScoreDurations),
            .rests = module.displays(Groover::DisplayFeature::ScoreRests),
            .groups = module.displays(Groover::DisplayFeature::ScoreGroups),
            .playSync = playSync,
            .skipsShown = module.displays(Groover::DisplayFeature::Skips)};
}

bool DisplayFrame::follow(const Input& input, float sampleRate)
{
    const bool hasVoice = input.channel < input.voices;
    const bool switched = input.channel != channel;
    bool dirty = switched || hasVoice != shown;
    const Params& taken = input.adopted || switched ? input.playing : playing.params;
    const Groover::DisplayVoice voice = input.voice;
    const int patternBeats = taken.bars * taken.beats;
    const Loop fitted = Loop::published(patternBeats, voice.firstBeat, voice.loopBeats);
    const auto rests = input.rests ? std::optional<Loop>(fitted) : std::nullopt;
    dirty |= playing.build(taken, scratch_, input.durations, rests, input.clockNote, input.score);
    dirty |= next.build(input.next, scratch_, input.durations, rests, input.clockNote, input.score);
    channel = input.channel;
    shown = hasVoice;
    const bool nextPending = next.params != playing.params || input.nextLoop != fitted;
    dirty = dirty || fitted != loop || input.nextLoop != nextLoop || nextPending != pending ||
            input.groups != groups;
    groups = input.groups;
    loop = fitted;
    nextLoop = input.nextLoop;
    pending = nextPending;
    patternBeat = shown && patternBeats > 0 && voice.loopBeat >= 0
                      ? loop.at(voice.loopBeat % loop.length)
                      : -1;
    hand = (static_cast<float>(patternBeat) + voice.within()) /
           static_cast<float>(std::max(patternBeats, 1));
    sounding = shown ? soundingSlot(input.gates.has(channel), voice.cursor) : -1;
    const int count = playing.pattern.count;
    lit.clear();
    if (switched || !shown) { glow.level = {}; }
    glow.fade(playing.params, input.seconds);
    if (shown) {
        for (int slot = 0; slot < count; ++slot) {
            const auto j = static_cast<std::size_t>(slot);
            if (slot == sounding ||
                (!switched && input.starts[j] != starts_[j] && playing.pattern.on[j])) {
                glow.level[j] = 1.0F;
            }
            if (glow.level[j] > 0.0F) { lit.push_back(slot); }
        }
    }
    starts_ = input.starts;
    const int cursor = std::min(voice.cursor, count);
    if (input.adopted || switched) {
        struck = {};
        struckCursor_ = cursor;
    }
    else if (cursor == struckCursor_ && voice.beats - struckBeats_ >= loop.length) {
        struck = {};
    }
    strikeSkips(struck, input.skipped, struckCursor_, cursor, count);
    struckCursor_ = cursor;
    struckBeats_ = voice.beats;
    changed = dirty;
    if (changed) {
        skipAllowance = groover::skipAllowance(drawn().pattern, nextLoop.bounds());
        for (Built* b : {&playing, &next}) {
            if (b->score.eventCount > 0) {
                layoutScore(b->score, b->pattern, b->params, loop, b->layout, groups);
            }
        }
    }
    skips = std::min(voice.skips, skipAllowance);
    swingBypass = input.swingBypass;
    clockNote = input.clockNote;
    beatMs = shown && sampleRate > 0.0F ? 1000.0F * voice.beatPeriod / sampleRate : 0.0F;
    return switched;
}

int DisplayFrame::soundingSlot(bool gate, int cursor) const
{
    if (!gate) { return -1; }
    const Pattern& pattern = playing.pattern;
    for (int slot = std::min(cursor, pattern.count) - 1; slot >= 0; --slot) {
        if (pattern.on[static_cast<std::size_t>(slot)]) { return slot; }
    }
    return -1;
}

int DisplayFrame::scoreSlot(int slot) const
{
    const Built& built = drawn();
    if (!shown || slot < 0 || playing.score.eventCount == 0 || built.score.eventCount == 0) {
        return -1;
    }
    if (!pending) { return slot; }
    const int first = playing.score.eventOf[static_cast<std::size_t>(slot)];
    const int start = playing.score.events[static_cast<std::size_t>(first)].start;
    const auto ticks =
        static_cast<std::int64_t>(start) * built.layout.patternTicks / playing.layout.patternTicks;
    const auto begin = built.score.events.begin();
    const auto after = std::upper_bound(
        begin, begin + built.score.eventCount, ticks,
        [](std::int64_t tick, const ScoreEvent& event) { return tick < event.start; });
    if (after == begin) { return -1; }
    const ScoreEvent& event = *(after - 1);
    return built.pattern.on[static_cast<std::size_t>(event.slot)] ? event.slot : -1;
}

int DisplayFrame::scoreTick() const
{
    if (!shown || patternBeat < 0 || loop.patternLength <= 0 || drawn().score.eventCount == 0 ||
        drawn().layout.events == 0) {
        return 0;
    }
    const ScoreLayout& layout = drawn().layout;
    const int relative = (patternBeat - loop.first + loop.patternLength) % loop.patternLength;
    const float within = std::min(hand * static_cast<float>(loop.patternLength) - patternBeat,
                                  std::nextafter(1.0F, 0.0F));
    const float at =
        (static_cast<float>(relative) + within) * layout.patternTicks / loop.patternLength;
    const int end = (relative + 1) * layout.patternTicks / loop.patternLength;
    return std::clamp(static_cast<int>(at), 0, std::min(end, layout.loopTicks) - 1);
}

bool DisplayFrame::struckSlot(int slot) const
{
    const auto j = static_cast<std::size_t>(slot);
    return Groover::skipped(struck, slot) && slot < playing.pattern.count &&
           playing.pattern.start[j] == drawn().pattern.start[j];
}

std::optional<SelectionWindow> selectionWindow(const Marks& marks)
{
    if (marks.densityListCount == 0 || marks.densitySelectedCount == 0) { return std::nullopt; }
    const auto share = [&marks](int ranks) {
        return static_cast<float>(ranks) / static_cast<float>(marks.densityListCount);
    };
    return SelectionWindow{share(marks.densityOffset), share(marks.densitySelectedCount)};
}

float spreadCut(float start, float end, float plain, float spread)
{ return std::clamp((plain - end) / (std::fabs(spread) * (plain - start)), 0.0F, 1.0F); }

float slotWidth(const Pattern& pattern, std::size_t slot)
{
    const float next =
        slot + 1 < static_cast<std::size_t>(pattern.count) ? pattern.start[slot + 1] : 1.0F;
    return next - pattern.start[slot];
}

float straightGateWidth(float gate, float swungWidth, float straightWidth)
{ return swungWidth > 0.0F ? gate * straightWidth / swungWidth : 0.0F; }

float plainEnd(const Params& params, const Pattern& pattern, std::size_t slot)
{
    if (params.durationSpread == 0.0F) { return pattern.end[slot]; }
    return pattern.start[slot] + gateShare(params.duration) * slotWidth(pattern, slot);
}

namespace {

constexpr int kLead = 12;
constexpr float kNarrowestBeat = 0.125F;
constexpr float kOverdue = 0.25F;

}  // namespace

bool TimelineRow::follow(const DisplayFrame::Input& input, const Groover::DisplayVoice& clock)
{
    frame.follow(input, 0.0F);
    const float voicePlace = walk(input, clock);
    bool dirty = frame.changed;
    if (dirty || walked_ != beats) {
        const auto shown = [](const std::vector<Beat>& all) {
            return std::find_if(all.begin(), all.end(),
                                [](const Beat& beat) { return beat.end > 0.0F; });
        };
        dirty |= !std::equal(shown(beats), beats.cend(), shown(walked_), walked_.cend());
        std::swap(beats, walked_);
        const std::vector<SlotTurn> before = std::move(slots);
        place(true, slots);
        place(false, playing);
        dirty |= slots != before;
    }
    std::bitset<kMaxSlots> turned;
    for (auto turn = slots.rbegin(); turn != slots.rend(); ++turn) {
        const auto j = static_cast<std::size_t>(turn->slot);
        const bool played = turn->start <= voicePlace;
        const bool struck = played && !turned[j] && frame.struckSlot(turn->slot);
        if (played) { turned.set(j); }
        dirty |= input.skipsShown && struck != turn->struck;
        turn->struck = struck;
    }
    sounding = -1;
    lit.clear();
    turned.reset();
    const bool high = input.gates.has(input.channel);
    if (!high && frame.lit.empty()) { return dirty; }
    for (int i = static_cast<int>(playing.size()) - 1; i >= 0; --i) {
        const SlotTurn& turn = playing[static_cast<std::size_t>(i)];
        const auto j = static_cast<std::size_t>(turn.slot);
        if (turn.start > voicePlace) { continue; }
        const bool latest = !turned[j];
        const bool struck = latest && Groover::skipped(frame.struck, turn.slot);
        turned.set(j);
        if (struck || !frame.playing.pattern.on[j]) { continue; }
        if (high && sounding < 0) { sounding = i; }
        if (i == sounding || (latest && frame.glow.level[j] > 0.0F)) { lit.push_back(i); }
    }
    return dirty;
}

float TimelineRow::walk(const DisplayFrame::Input& input, const Groover::DisplayVoice& clock)
{
    walked_.clear();
    constexpr float kNowhere = std::numeric_limits<float>::lowest();
    const Groover::DisplayVoice& voice = input.voice;
    if (frame.nextLoop.length == 0) { return kNowhere; }
    const bool started = frame.patternBeat >= 0 && clock.loopBeat >= 0;
    float now = 0.0F;
    float width = 1.0F;
    if (started) {
        const float period = clock.beatPeriod > 0.0F ? clock.beatPeriod : voice.beatPeriod;
        now = static_cast<float>(clock.beats % kPageBeats);
        if (period > 0.0F) {
            now += static_cast<float>(voice.beatAt - clock.beatAt) / period;
            if (voice.beatPeriod > 0.0F) {
                width = std::max(voice.beatPeriod / period, kNarrowestBeat);
            }
        }
    }
    const bool past = now >= kPageBeats;
    const bool restarted = clock.beatAt != clock_.beatAt && clock.beats <= clock_.beats;
    const bool moved =
        voice.beatAt != voice_.beatAt || restarted || timelinePage(clock) != timelinePage(clock_);
    clock_ = clock;
    if (!started || (moved && !past && timelineHand(clock) <= now + width + kOverdue)) {
        now_ = now;
        width_ = width;
    }
    if (!past) { voice_ = voice; }
    const auto at = [&](int beat) {
        return std::round((now_ + static_cast<float>(beat) * width_) * 1024.0F) / 1024.0F;
    };
    const int beats = started ? voice_.beats : 0;
    const int back =
        started ? std::min(kLead + std::max(0, static_cast<int>(std::ceil(now_ / width_))), beats)
                : 0;
    for (int beat = -back; now_ + static_cast<float>(beat) * width_ < kPageBeats; ++beat) {
        walked_.push_back(
            {at(beat), at(beat + 1), frame.nextLoop.beat(beats + beat, input.playSync),
             frame.loop.length > 0 ? frame.loop.beat(beats + beat, input.playSync) : 0});
    }
    if (!started || past) { return kNowhere; }
    const float within = std::min(voice.within() + kOnBeat, 1.0F - 2.0F * kOnBeat);
    const Beat& current = walked_[static_cast<std::size_t>(back)];
    return current.start + within * (current.end - current.start);
}

void TimelineRow::place(bool preview, std::vector<SlotTurn>& turns)
{
    const Loop& loop = preview ? frame.nextLoop : frame.loop;
    const DisplayFrame::Built& from = preview ? frame.drawn() : frame.playing;
    const int patternBeats = loop.patternLength;
    turns.clear();
    if (from.pattern.count == 0) { return; }
    int open = -1;
    for (const Beat& beat : beats) {
        const int patternBeat = loop.at(preview ? beat.loopBeat : beat.playingBeat);
        const float first = beforeBeat(patternBeat, patternBeats);
        const float end = beforeBeat(patternBeat + 1, patternBeats);
        const auto at = [&](float share) {
            return beat.start +
                   (share * static_cast<float>(patternBeats) - static_cast<float>(patternBeat)) *
                       (beat.end - beat.start);
        };
        for (int slot = 0; slot < from.pattern.count; ++slot) {
            const auto j = static_cast<std::size_t>(slot);
            const float start = from.pattern.start[j];
            if (start < first || start >= end) { continue; }
            if (from.pattern.on[j]) {
                if (open >= 0) {
                    SlotTurn& gate = turns[static_cast<std::size_t>(open)];
                    gate.end = std::min(gate.end, at(start));
                    gate.plain = std::min(gate.plain, at(start));
                }
                open = static_cast<int>(turns.size());
            }
            turns.push_back({at(start), at(from.pattern.end[j]),
                             at(plainEnd(from.params, from.pattern, j)), slot});
        }
    }
    std::erase_if(turns,
                  [](const SlotTurn& turn) { return std::max(turn.end, turn.plain) <= 0.0F; });
}

bool Timeline::follow(Groover& module, const DisplayFrame::Input& shown)
{
    const bool scores = module.patternView == Groover::PatternView::Score;
    const bool timeline = module.patternView == Groover::PatternView::Timeline;
    const bool multi = module.multiChannel();
    const int channels = multi ? shown.voices : std::min(shown.voices, timeline ? 1 : 0);
    const auto count = static_cast<std::size_t>(module.flapOpen ? channels : 0);
    inputs_.resize(count);
    for (std::size_t i = 0; i < count; ++i) {
        const int channel = multi ? static_cast<int>(i) : shown.channel;
        inputs_[i] = channel == shown.channel ? shown : displayInput(module, channel);
        inputs_[i].score = scores;
        inputs_[i].seconds = shown.seconds;
    }
    const Groover::DisplayVoice clock = module.displayVoice(0);
    const int page = count > 0 && (timeline || scores) ? timelinePage(clock) : 0;
    bool dirty = count != rows.size();
    if (dirty) {
        if (count == 0) { rows = {}; }
        rows.resize(count);
        turn.select(page, true);
    }
    for (std::size_t i = 0; i < count; ++i) {
        DisplayFrame& frame = rows[i].frame;
        if (timeline) { dirty |= rows[i].follow(inputs_[i], clock); }
        else if (scores) {
            frame.follow(inputs_[i], 0.0F);
        }
        else {
            const Groover::SkipMask struck = frame.shownStrikes(inputs_[i].skipsShown);
            frame.follow(inputs_[i], 0.0F);
            dirty |= frame.changed || frame.shownStrikes(inputs_[i].skipsShown) != struck;
        }
    }
    hand = count > 0 && clock.loopBeat >= 0 ? timelineHand(clock) : -1.0F;
    if (dirty) { turn.select(page, false); }
    else {
        turn.pages[static_cast<std::size_t>(turn.front)] = page;
    }
    return dirty;
}

const char* legendFigure(const Groover* module) noexcept
{
    const auto view = module != nullptr ? module->patternView : Groover::PatternView::Circular;
    return Groover::kViews[static_cast<std::size_t>(view)].figure;
}

namespace {
[[nodiscard]] bool standsForSlot(const Tree& tree, int node)
{
    const auto j = static_cast<std::size_t>(node);
    return tree.role[j] == Role::Pulse && tree.nodes[j].childCount == 1;
}
}  // namespace

int treeSlot(const Tree& tree, int node)
{
    const Node at = tree.nodes[static_cast<std::size_t>(node)];
    if (at.childCount == 0) { return tree.timeOf[static_cast<std::size_t>(node)]; }
    return standsForSlot(tree, node) ? tree.timeOf[at.firstChild] : -1;
}

void layOutTree(const DisplayFrame::Built& built,
                bool shortenedShown,
                bool restsShown,
                Rect area,
                TreeLayout& out)
{
    const Tree& tree = built.tree;
    const Pattern& pattern = built.pattern;
    std::array<double, kMaxNodes> from{};
    std::array<int, kMaxNodes> depth{};
    int deepest = 0;
    for (int n = 0; n < tree.nodeCount; ++n) {
        const Node node = tree.nodes[static_cast<std::size_t>(n)];
        double start = from[static_cast<std::size_t>(n)];
        for (int c = node.firstChild; c < node.firstChild + node.childCount; ++c) {
            const auto j = static_cast<std::size_t>(c);
            from[j] = start;
            start += tree.span[j];
            depth[j] = depth[static_cast<std::size_t>(n)] + 1;
            out[j].parent = n;
        }
        if (treeSlot(tree, n) < 0) {
            deepest = std::max(deepest, depth[static_cast<std::size_t>(n)]);
        }
    }
    out[0].parent = -1;
    const bool wholeBar = built.treePoints() > tree.nodeCount;
    const float row = area.size.y / static_cast<float>(deepest + (wholeBar ? 2 : 1));
    const auto x = [&area](double share) {
        return area.pos.x + static_cast<float>(share) * area.size.x;
    };
    for (int n = 0; n < tree.nodeCount; ++n) {
        const auto j = static_cast<std::size_t>(n);
        const int slot = treeSlot(tree, n);
        if (slot < 0) {
            const int level = depth[j] + (wholeBar && tree.role[j] == Role::Pulse ? 1 : 0);
            out[j].at =
                Vec(x(from[j] + 0.5 * tree.span[j]), area.pos.y + static_cast<float>(level) * row);
            continue;
        }
        const auto k = static_cast<std::size_t>(slot);
        const float end = shortenedShown ? plainEnd(built.params, pattern, k) : pattern.end[k];
        out[j].at = Vec(x(0.5 * (pattern.start[k] + end)), area.getBottom());
    }
    const Marks& marks = built.marks;
    const auto inTuplet = [&marks](double share) {
        return std::any_of(marks.tuplets.begin(), marks.tuplets.begin() + marks.tupletCount,
                           [share](const Arc& arc) { return share > arc.from && share < arc.to; });
    };
    const auto kind = [&](std::size_t j) {
        const Node node = tree.nodes[j];
        if (tree.role[j] == Role::Bar) { return TreeBranch::Bar; }
        if (tree.role[j] == Role::Hit) { return TreeBranch::Hit; }
        if (tree.role[j] == Role::Group && built.params.grouping.pulses() > 0) {
            return TreeBranch::Group;
        }
        if (tree.role[j] != Role::Pulse &&
            (node.childCount == 0 || tree.role[node.firstChild] != Role::Pulse)) {
            return TreeBranch::Split;
        }
        return inTuplet(from[j] + 0.5 * tree.span[j]) ? TreeBranch::Tuplet : TreeBranch::Pulses;
    };
    for (int n = tree.nodeCount - 1; n > 0; --n) {
        const auto j = static_cast<std::size_t>(n);
        const Node node = tree.nodes[j];
        const int slot = treeSlot(tree, n);
        const auto k = static_cast<std::size_t>(slot);
        bool toBox = slot >= 0 && (restsShown || pattern.on[k]);
        for (int c = node.firstChild; slot < 0 && c < node.firstChild + node.childCount; ++c) {
            toBox = toBox || out[static_cast<std::size_t>(c)].branch != TreeBranch::Hidden;
        }
        const int parent = out[j].parent;
        out[j].branch = toBox && !standsForSlot(tree, parent) ? kind(j) : TreeBranch::Hidden;
    }
    for (int n = tree.nodeCount; n < built.treePoints(); ++n) {
        const auto bar = tree.pulseGroups[static_cast<std::size_t>(n - tree.nodeCount)];
        TreePoint& group = out[static_cast<std::size_t>(n)];
        group = {out[bar].at.plus(Vec(0.0F, row)), bar};
        const Node node = tree.nodes[bar];
        for (int c = node.firstChild; c < node.firstChild + node.childCount; ++c) {
            TreePoint& pulse = out[static_cast<std::size_t>(c)];
            pulse.parent = n;
            if (pulse.branch != TreeBranch::Hidden) { group.branch = TreeBranch::Group; }
        }
    }
}

int DisplayFrame::litSlot(bool everySlot) const
{
    if (!everySlot) { return sounding; }
    if (patternBeat < 0) { return -1; }
    const float* starts = playing.pattern.start.data();
    return static_cast<int>(std::upper_bound(starts, starts + playing.pattern.count, hand) -
                            starts) -
           1;
}

void TreeGlow::follow(const DisplayFrame& frame,
                      const TreeLayout& layout,
                      bool everySlot,
                      float seconds)
{
    fade(frame.playing.params, seconds);
    const auto light = [&](int slot, float strength) {
        for (int node = frame.playing.tree.hitOf(slot); node >= 0;
             node = layout[static_cast<std::size_t>(node)].parent) {
            float& branch = level[static_cast<std::size_t>(node)];
            branch = std::max(branch, strength);
        }
    };
    for (const int slot : frame.lit) {
        light(slot, frame.glow.level[static_cast<std::size_t>(slot)]);
    }
    const int held = frame.litSlot(everySlot);
    if (held >= 0) { light(held, 1.0F); }
}

int timelineRowAt(float y, float height, std::size_t count)
{
    const int row = static_cast<int>(std::floor(y / height));
    return row >= 0 && row < static_cast<int>(count) ? row : -1;
}

Rect channelCell(Rect area, std::size_t count, std::size_t channel)
{
    const auto columns = static_cast<std::size_t>(std::ceil(std::sqrt(static_cast<float>(count))));
    const auto lines = static_cast<float>((count + columns - 1) / columns);
    const float side = std::min(area.size.x / static_cast<float>(columns), area.size.y / lines);
    const Vec first = area.pos.plus(
        area.size.minus(Vec(static_cast<float>(columns), lines).mult(side)).div(2.0F));
    return {
        first.plus(Vec(static_cast<float>(channel % columns), static_cast<float>(channel / columns))
                       .mult(side)),
        Vec(side, side)};
}

int channelAt(Rect area, std::size_t count, Vec point)
{
    for (std::size_t i = 0; i < count; ++i) {
        if (channelCell(area, count, i).contains(point)) { return static_cast<int>(i); }
    }
    return -1;
}

}  // namespace groover

Groover::~Groover() = default;

groover::DisplayFrame& Groover::frame()
{ return *frame_; }

void Groover::syncLayerButtons(helper::VoiceMask presses, double now)
{
    const int voices = displayVoices();
    for (int layer : presses) {
        if (layer < voices) { pickedLayer = layer; }
        else {
            refusedAt_[static_cast<std::size_t>(layer)] = now;
        }
    }
    for (int layer = 0; layer < kMaxVoices; ++layer) {
        params[PARAM_SELECT + layer].setValue(layer == pickedLayer ? 1.0F : 0.0F);
    }
}

void Groover::followLayerButtons(double now)
{
    helper::VoiceMask down;
    bool changed = false;
    for (int layer = 0; layer < kMaxVoices; ++layer) {
        const float value = params[PARAM_SELECT + layer].getValue();
        if (value > 0.5F) { down |= helper::VoiceMask::of(layer); }
        if (value != (layer == pickedLayer ? 1.0F : 0.0F)) { changed = true; }
    }
    const auto presses = down.without(heldLayers_ | helper::VoiceMask::of(pickedLayer));
    heldLayers_ = down;
    if (changed) { syncLayerButtons(presses, now); }
}

bool Groover::layerBlinking(int layer, double now) const
{
    constexpr double kBlink = 0.15;
    const double elapsed = now - refusedAt_[static_cast<std::size_t>(layer)];
    return elapsed < kBlink || (elapsed >= 2 * kBlink && elapsed < 3 * kBlink);
}

int Groover::shownLayer() const noexcept
{ return voiceCount_ > 0 ? std::min(pickedLayer, voiceCount_ - 1) : pickedLayer; }
