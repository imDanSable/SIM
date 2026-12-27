#include "GrooverScore.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace groover {
namespace {

struct Engraving {
    const Tree& tree;
    const Pattern& pattern;
    std::optional<Loop> rests;
    int clockTicks;
    int breve;
    int pulseTicks;
    int barTicks;
    double patternTicks;
    Score& out;
    int at = 0;
    int slot = 0;
};

void addTuplet(Score& out, int first, int number, int normal)
{
    out.tuplets[static_cast<std::size_t>(out.tupletCount++)] = ScoreTuplet{
        static_cast<std::uint16_t>(first), static_cast<std::uint16_t>(out.eventCount - 1),
        static_cast<std::uint8_t>(number), static_cast<std::uint8_t>(normal)};
}

struct Written {
    int k;
    int normal;
    int dots = 0;
};

Written plain(int t, int s)
{
    int k = 0;
    for (; s > t && s % 2 == 0; s /= 2) {
        --k;
    }
    for (; 2 * s <= t; s *= 2) {
        ++k;
    }
    return {k, s};
}

Written written(int t, int s)
{
    if (2 * s % 3 == 0) {
        const Written dotted = plain(t, 2 * s / 3);
        if (dotted.normal == t) { return {dotted.k, t, 1}; }
    }
    return plain(t, s);
}

void addEvent(Engraving& e, int length, int value, bool tied, int dots = 0)
{
    e.out.events[static_cast<std::size_t>(e.out.eventCount++)] =
        ScoreEvent{e.at,
                   length,
                   static_cast<std::int8_t>(value),
                   tied,
                   static_cast<std::uint16_t>(e.slot),
                   static_cast<std::uint8_t>(dots)};
    e.at += length;
}

void addNote(Engraving& e, int length, int value, int dots)
{
    e.out.eventOf[static_cast<std::size_t>(e.slot)] = static_cast<std::uint16_t>(e.out.eventCount);
    const int before = e.barTicks - e.at % e.barTicks;
    if (value < e.breve || 2 * before == length) {
        addEvent(e, length / 2, value + 1, true, dots);
        addEvent(e, length / 2, value + 1, false, dots);
    }
    else if (before >= length) {
        addEvent(e, length, value, false, dots);
    }
    else {
        const int first = e.out.eventCount;
        const int third = 3 * before == length ? 1 : 0;
        addEvent(e, before, value + third, true);
        addEvent(e, length - before, value + 1 - third, false);
        if (dots == 0) { addTuplet(e.out, first, 3, 2); }
    }
    ++e.slot;
}

struct Run {
    int node;
    int count;
    int ticks;
    int written;
    int value;
    int dots;
};

struct Parts {
    std::array<Run, 64> runs;
    int count = 0;
    int normal = 0;
};

int ticksOf(const Engraving& e, int node)
{ return static_cast<int>(std::lround(e.tree.span[node] * e.patternTicks)); }

Parts partsOf(const Engraving& e, const Run& r)
{
    Parts out;
    const auto add = [&](int node, int count, int value, int dots, bool flat) {
        const int ticks = count * ticksOf(e, node);
        const int note = static_cast<int>(std::ldexp((2 + dots) * e.clockTicks, -value - 1));
        out.runs[static_cast<std::size_t>(out.count++)] =
            Run{node, count, ticks, flat ? count * note : ticks, value, dots};
    };
    const Node& n = e.tree.nodes[r.node];
    if (r.count > 1) {
        for (int i = 0; i < r.count; ++i) {
            add(r.node + i, 1, r.value, r.dots, true);
        }
        return out;
    }
    if (n.childCount == 0) { return out; }
    const Role children = e.tree.role[n.firstChild];
    const bool preRatchetSlot = children == Role::Hit;
    if (!preRatchetSlot && children != Role::Pulse) {
        for (int c = 0; c < n.childCount; ++c) {
            add(n.firstChild + c, 1, r.value, r.dots, false);
        }
        return out;
    }
    const Written w =
        written(n.childCount, preRatchetSlot ? 1 + 2 * r.dots : r.ticks / e.pulseTicks);
    out.normal = w.normal != n.childCount ? w.normal : 0;
    for (int c = 0; c < n.childCount;) {
        const int size = n.childCount <= 3                                                ? 1
                         : (n.childCount == 6 && out.normal > 0) || n.childCount - c == 3 ? 3
                                                                                          : 2;
        add(n.firstChild + c, size, r.value + r.dots + w.k, w.dots, true);
        c += size;
    }
    return out;
}

int firstSlot(const Tree& tree, int node)
{
    while (tree.nodes[node].childCount > 0) {
        node = tree.nodes[node].firstChild;
    }
    return tree.timeOf[node];
}

int slotEnd(const Tree& tree, int node)
{
    while (tree.nodes[node].childCount > 0) {
        node = tree.nodes[node].firstChild + tree.nodes[node].childCount - 1;
    }
    return tree.timeOf[node] + 1;
}

struct RestValue {
    int value;
    int dots;
};

std::optional<RestValue> restValue(const Engraving& e, int written)
{
    const auto scaled = std::int64_t{written} << 8;
    for (int value = -2; value <= 8; ++value) {
        const auto plain = std::int64_t{e.clockTicks} << (8 - value);
        if (scaled == plain) { return RestValue{value, 0}; }
        if (2 * scaled == 3 * plain) { return RestValue{value, 1}; }
    }
    return std::nullopt;
}

bool fits(const Engraving& e, int ticks)
{
    const auto inside = [&](int tick) {
        return e.at < tick && tick < e.at + ticks && tick % e.barTicks != 0;
    };
    const bool bars = e.at % e.barTicks == 0 && ticks % e.barTicks == 0;
    return (bars || e.at % e.barTicks + ticks <= e.barTicks) && !inside(e.rests->first) &&
           !inside((e.rests->first + e.rests->length) % e.rests->patternLength);
}

bool silent(const Engraving& e, int end)
{
    for (int slot = e.slot; slot < end; ++slot) {
        if (e.pattern.on[static_cast<std::size_t>(slot)]) { return false; }
    }
    return true;
}

void addRest(Engraving& e, int ticks, RestValue value, bool bar, int end)
{
    const int length = bar ? e.barTicks : ticks;
    for (int slot = e.slot, at = 0; slot < end; ++slot) {
        e.out.eventOf[static_cast<std::size_t>(slot)] =
            static_cast<std::uint16_t>(e.out.eventCount + at / length);
        at += ticksOf(e, e.tree.nodeCount - e.tree.leafCount + slot);
    }
    for (int at = 0; at < ticks; at += length) {
        ScoreEvent& rest = e.out.events[static_cast<std::size_t>(e.out.eventCount)];
        addEvent(e, length, value.value, false);
        rest.dots = static_cast<std::uint8_t>(value.dots);
        rest.bar = bar;
    }
    e.slot = end;
}

bool collate(Engraving& e, const Run& r)
{
    const int end = slotEnd(e.tree, r.node + r.count - 1);
    if (!fits(e, r.ticks) || !silent(e, end)) { return false; }
    if (r.ticks % e.barTicks == 0) {
        int notes = 0;
        while ((e.clockTicks << (notes + 1)) <= e.barTicks) {
            ++notes;
        }
        addRest(e, r.ticks, {-notes, 0}, true, end);
        return true;
    }
    const auto value = restValue(e, r.written);
    if (value) { addRest(e, r.ticks, *value, false, end); }
    return value.has_value();
}

void engraveRun(Engraving& e, const Run& r);

int lead(Engraving& e, const Run& r, const Parts& p)
{
    const auto into = [&](const Run& note, int ticks, int written, int dots) {
        const int at = firstSlot(e.tree, note.node);
        const auto value = restValue(e, written);
        if (!e.pattern.on[static_cast<std::size_t>(at)] || !silent(e, at) || !fits(e, ticks) ||
            !value || value->dots != dots) {
            return false;
        }
        addRest(e, ticks, *value, false, at);
        return true;
    };
    const auto& part = p.runs;
    if (p.count == 3 && part[0].ticks == part[1].ticks && part[1].ticks == part[2].ticks &&
        (r.ticks < e.barTicks || part[0].ticks < kScoreTicks) &&
        into(part[2], 2 * part[0].ticks, 2 * part[0].written, 0)) {
        return 2;
    }
    if (p.count != 2 || part[0].ticks != part[1].ticks ||
        (p.normal == 0 && (r.ticks != kScoreTicks || e.clockTicks != kScoreTicks))) {
        return 0;
    }
    const Parts half = partsOf(e, part[1]);
    const auto& quarter = half.runs;
    if (half.count == 2 && half.normal == 0 && quarter[0].ticks == quarter[1].ticks &&
        into(quarter[1], 3 * quarter[0].ticks, 3 * quarter[0].written, 1)) {
        engraveRun(e, quarter[1]);
        return 2;
    }
    return 0;
}

void engraveRun(Engraving& e, const Run& r)
{
    if (r.count == 1 && e.tree.nodes[r.node].childCount == 0) {
        addNote(e, r.ticks, r.value, r.dots);
        return;
    }
    if (e.rests && collate(e, r)) { return; }
    const Parts p = partsOf(e, r);
    const int first = e.out.eventCount;
    for (int i = e.rests ? lead(e, r, p) : 0; i < p.count; ++i) {
        engraveRun(e, p.runs[static_cast<std::size_t>(i)]);
    }
    if (p.normal > 0) { addTuplet(e.out, first, e.tree.nodes[r.node].childCount, p.normal); }
}

}  // namespace

void engrave(const Params& p,
             const Scratch& s,
             const Pattern& pattern,
             std::optional<Loop> rests,
             Score& out,
             int clockNote)
{
    out.eventCount = out.tupletCount = 0;
    const int patternBeats = p.bars * p.beats;
    const int pulseValue = p.rate == 1 ? 0 : p.rate == 4 ? 2 : 1;
    if (rests) { rests = rests->ticks(patternBeats * kScoreTicks); }
    Engraving e{s.tree,
                pattern,
                rests,
                p.rate == 3 ? 2 * kScoreTicks / 3 : kScoreTicks,
                -2 - clockNote,
                kScoreTicks / p.rate,
                p.beats * kScoreTicks,
                static_cast<double>(patternBeats) * kScoreTicks,
                out};
    engraveRun(e, Run{0, 1, patternBeats * kScoreTicks, patternBeats * kScoreTicks, pulseValue, 0});
}

void applyDurations(const Pattern& pattern, Score& score, bool collated)
{
    struct Cut {
        float share;
        std::int8_t flags;
        std::uint8_t dots;
    };
    constexpr std::array<Cut, 4> kCuts{{{0.25F, 2, 0}, {0.5F, 1, 0}, {0.75F, 1, 1}, {1.0F, 0, 0}}};
    constexpr std::array<Cut, 3> kDottedCuts{{{1.0F / 3, 1, 0}, {2.0F / 3, 0, 0}, {1.0F, 0, 1}}};
    const auto cutWhere = [](std::span<const Cut> cuts, const auto& holds) {
        for (std::size_t i = 0; i + 1 < cuts.size(); ++i) {
            if (holds(0.5F * (cuts[i].share + cuts[i + 1].share))) { return cuts[i]; }
        }
        return cuts.back();
    };
    constexpr std::array<Cut, 2> kHalfCuts{{kCuts[1], kCuts[3]}};
    const auto cutsOf = [&](const ScoreEvent& event) -> std::span<const Cut> {
        if (event.dots > 0) { return kDottedCuts; }
        if (scoreValue(event, 2) == 9) { return kHalfCuts; }
        return kCuts;
    };
    const auto nearest = [&](float share, const ScoreEvent& event) {
        return cutWhere(cutsOf(event), [share](float limit) { return share <= limit; });
    };
    const int count = score.eventCount;
    std::array<ScoreEvent, kMaxEngravedEvents> source;
    std::copy_n(score.events.begin(), count, source.begin());
    std::array<std::uint16_t, kMaxEngravedEvents + 1> first;
    score.eventCount = 0;
    for (int i = 0; i < count;) {
        const auto slot = source[static_cast<std::size_t>(i)].slot;
        const int start = source[static_cast<std::size_t>(i)].start;
        int end = i + 1;
        while (end < count && source[static_cast<std::size_t>(end)].slot == slot) {
            ++end;
        }
        const ScoreEvent& last = source[static_cast<std::size_t>(end - 1)];
        const float from = pattern.start[slot];
        const float length = (slot + 1 < pattern.count ? pattern.start[slot + 1] : 1.0F) - from;
        const float share =
            pattern.on[slot]
                ? cutWhere(cutsOf(last),
                           [&](float limit) { return pattern.end[slot] <= from + limit * length; })
                      .share
                : 0.0F;
        const int gateEnd =
            start + static_cast<int>(std::lround((last.start + last.length - start) * share));
        for (; i < end; ++i) {
            const ScoreEvent& original = source[static_cast<std::size_t>(i)];
            first[static_cast<std::size_t>(i)] = static_cast<std::uint16_t>(score.eventCount);
            int gate = std::clamp(gateEnd - original.start, 0, original.length);
            if (gate > 0 && gate < original.length) {
                const Cut cut = nearest(static_cast<float>(gate) / original.length, original);
                gate = static_cast<int>(std::lround(original.length * cut.share));
            }
            const auto add = [&](int at, int length, bool rest) {
                ScoreEvent event = original;
                event.start = at;
                event.length = length;
                const Cut cut = nearest(static_cast<float>(length) / original.length, original);
                event.value += cut.flags;
                event.dots = cut.dots;
                event.rest = rest;
                event.tied = !rest && original.tied && gateEnd > original.start + original.length;
                score.events[static_cast<std::size_t>(score.eventCount++)] = event;
            };
            if (gate > 0) { add(original.start, gate, false); }
            const int half =
                collated && gate > 0 && 3 * gate < original.length ? original.length / 2 : gate;
            if (half > gate) { add(original.start + gate, half - gate, true); }
            if (half < original.length) {
                add(original.start + half, original.length - half, true);
            }
        }
    }
    first[static_cast<std::size_t>(count)] = static_cast<std::uint16_t>(score.eventCount);
    for (int slot = 0; slot < pattern.count; ++slot) {
        score.eventOf[static_cast<std::size_t>(slot)] =
            first[score.eventOf[static_cast<std::size_t>(slot)]];
    }
    for (int t = 0; t < score.tupletCount; ++t) {
        ScoreTuplet& tuplet = score.tuplets[static_cast<std::size_t>(t)];
        tuplet.first = first[tuplet.first];
        tuplet.last = first[tuplet.last + 1] - 1;
    }
}

std::optional<int> ScoreBeamGroup::flag() const
{ return count == 1 && levels > 0 ? std::optional<int>{notes[0].position} : std::nullopt; }

std::optional<ScoreBeam> ScoreBeamGroup::beam(int level, int from) const
{
    if (count < 2) { return std::nullopt; }
    while (from < count && notes[static_cast<std::size_t>(from)].levels < level) {
        ++from;
    }
    if (from == count) { return std::nullopt; }
    int last = from;
    while (last + 1 < count && notes[static_cast<std::size_t>(last + 1)].levels >= level &&
           (level == 1 || notes[static_cast<std::size_t>(last + 1)].position ==
                              notes[static_cast<std::size_t>(last)].position + 1)) {
        ++last;
    }
    const auto kind = last > from ? ScoreBeamKind::Joined
                      : from == 0 ? ScoreBeamKind::RightStub
                                  : ScoreBeamKind::LeftStub;
    return ScoreBeam{from, last, kind};
}

void groupScoreBeams(const Score& score,
                     const Pattern& pattern,
                     const ScoreLayout& layout,
                     int clockNote,
                     int first,
                     int last,
                     ScoreBeamGroup& out)
{
    const auto event = [&](int p) -> const ScoreEvent& {
        return score.events[static_cast<std::size_t>(scoreEvent(score, layout, p))];
    };
    const auto beamable = [&](int p) {
        return !event(p).sounds(pattern) || scoreBeams(scoreValue(event(p), clockNote)) > 0;
    };
    out.end = first + 1;
    while (out.end < last &&
           layout.joins[static_cast<std::size_t>(scoreEvent(score, layout, out.end))] &&
           beamable(out.end - 1) && beamable(out.end)) {
        ++out.end;
    }
    out.count = out.levels = 0;
    for (int p = first; p < out.end; ++p) {
        if (!event(p).sounds(pattern)) { continue; }
        const int levels = scoreBeams(scoreValue(event(p), clockNote));
        out.notes[static_cast<std::size_t>(out.count++)] = {p, levels};
        out.levels = std::max(out.levels, levels);
    }
}

ScoreFit fitScore(const Score& score,
                  const Pattern& pattern,
                  const ScoreLayout& layout,
                  const ScorePages& pages,
                  int clockNote,
                  float height,
                  float largest)
{
    float top = kScoreStaffY - kScoreStem - 0.4F * kScoreSpace;
    float rests = kScoreStaffY;
    for (int p = 0; p < layout.events; ++p) {
        const auto& event = score.events[static_cast<std::size_t>(scoreEvent(score, layout, p))];
        const int value = scoreValue(event, clockNote);
        if (!event.sounds(pattern)) {
            const auto& glyph = scoreRestGlyph(value);
            top = std::min(top, kScoreStaffY + glyph.top * kScoreGlyphScale);
            rests = std::max(rests, kScoreStaffY + glyph.bottom * kScoreGlyphScale);
        }
    }
    float bottom = std::max(kScoreStaffY + 3.0F * kScoreSpace, rests);
    const float groupY = std::max(kScoreGroupY, rests + 0.5F * kScoreSpace);
    if (layout.groupCount > 0) {
        bottom = std::max(bottom, groupY + kScoreGroupLabel + 0.25F * kScoreGroupDigits);
    }
    ScoreBeamGroup group;
    for (int i = 0; i < pages.count; ++i) {
        const auto& page = pages.pages[static_cast<std::size_t>(i)];
        for (int from = page.first; from < page.end; from = group.end) {
            groupScoreBeams(score, pattern, layout, clockNote, from, page.end, group);
            top = std::min(top, scoreStemTop(group.levels));
            if (group.flag()) {
                const auto& glyph = kScoreFlagGlyphs[static_cast<std::size_t>(group.levels - 1)];
                top = std::min(top, scoreStemTop(group.levels) + glyph.top * kScoreGlyphScale);
            }
        }
    }
    for (int t = 0; t < score.tupletCount; ++t) {
        const auto& tuplet = score.tuplets[static_cast<std::size_t>(t)];
        int beams = 0;
        bool visible = false;
        for (int i = tuplet.first; i <= tuplet.last; ++i) {
            if (scorePosition(score, layout, i) >= layout.events) { continue; }
            visible = true;
            const auto& event = score.events[static_cast<std::size_t>(i)];
            if (event.sounds(pattern)) {
                beams = std::max(beams, scoreBeams(scoreValue(event, clockNote)));
            }
        }
        if (visible) {
            top = std::min(top,
                           scoreStemTop(beams) - kScoreBracketRise -
                               kScoreBracketStep * (layout.nest[static_cast<std::size_t>(t)] - 1) +
                               0.75F * kScoreSpace + kScoreTupletGlyphTop * kScoreGlyphScale);
        }
    }
    const float scale = std::min(largest, (height - 2.0F) / (bottom - top));
    return {scale, std::max(1.0F - top * scale, std::min(0.0F, height - 1.0F - bottom * scale)),
            groupY};
}

ScoreFit fitScorePages(const Score& score,
                       const Pattern& pattern,
                       const ScoreLayout& layout,
                       const Marks& marks,
                       int clockNote,
                       float width,
                       float pinned,
                       float height,
                       float largest,
                       ScorePages& out)
{
    const auto at = [&](float scale) {
        paginateScore(score, layout, marks, width / scale - pinned, out);
        return fitScore(score, pattern, layout, out, clockNote, height, std::min(largest, scale));
    };
    ScoreFit fit = at(1.0F);
    for (int i = 0; i < out.count; ++i) {
        fit.scale =
            std::min(fit.scale, width / (pinned + out.pages[static_cast<std::size_t>(i)].width));
    }
    return fit.scale < 1.0F ? at(fit.scale) : fit;
}

void layoutScoreGroups(const Score& score, const Params& params, ScoreLayout& out)
{
    out.groupCount = 0;
    if (out.events == 0) { return; }
    const auto tick = [&](int p) {
        return p == out.events
                   ? out.loopTicks
                   : (score.events[static_cast<std::size_t>(scoreEvent(score, out, p))].start -
                      out.loopFrom + out.patternTicks) %
                         out.patternTicks;
    };
    const auto x = [&](int p) {
        return p == out.events ? out.width
                               : out.x[static_cast<std::size_t>(scoreEvent(score, out, p))];
    };
    const auto xAt = [&](int t) {
        int p = 0;
        while (p + 1 < out.events && tick(p + 1) <= t) {
            ++p;
        }
        const float share =
            std::clamp(static_cast<float>(t - tick(p)) / static_cast<float>(tick(p + 1) - tick(p)),
                       0.0F, 1.0F);
        return std::pair{x(p) + share * (x(p + 1) - x(p)), 0.0F < share && share < 1.0F};
    };
    const int pulse = kScoreTicks / params.rate;
    forEachGroup(params, [&](int first, int size) {
        const int from = (first * pulse - out.loopFrom + out.patternTicks) % out.patternTicks;
        for (const int r0 : {from, from - out.patternTicks}) {
            const int r1 = r0 + size * pulse;
            const int a = std::max(r0, 0);
            const int b = std::min(r1, out.loopTicks);
            const float x0 = xAt(a).first;
            const auto [end, inside] = xAt(b);
            const float x1 = end - (inside ? kScoreGroupInnerGap : kScoreGroupGap);
            if (a < b && x0 < x1) {
                out.groups[static_cast<std::size_t>(out.groupCount++)] = {x0, x1, size, a == r0,
                                                                          b == r1};
            }
        }
    });
}

float scoreBarRestX(const ScoreLayout& layout, int p, int value)
{
    float bounds = -scoreRestGlyph(value).advance * kScoreGlyphScale;
    for (int b = 0; b < layout.barlineCount; ++b) {
        const ScoreBarline& bar = layout.barlines[static_cast<std::size_t>(b)];
        if (bar.before == p || bar.before == p + 1) { bounds += bar.x; }
    }
    return 0.5F * bounds;
}

void paginateScore(const Score& score,
                   const ScoreLayout& layout,
                   const Marks& marks,
                   float width,
                   ScorePages& out)
{
    out.count = 0;
    if (score.eventCount == 0 || layout.events == 0) { return; }
    const auto event = [&](int j) -> const ScoreEvent& {
        return score.events[static_cast<std::size_t>(scoreEvent(score, layout, j))];
    };
    const auto x = [&](int j) {
        return j == layout.events
                   ? layout.width
                   : layout.x[static_cast<std::size_t>(scoreEvent(score, layout, j))];
    };
    const auto tick = [&](int j) {
        return j == layout.events
                   ? layout.loopTicks
                   : (event(j).start - layout.loopFrom + layout.patternTicks) % layout.patternTicks;
    };
    std::bitset<kMaxScoreEvents + 1> groups;
    for (int c = 0; c < marks.pulseGroupCount; ++c) {
        const int start = static_cast<int>(
            std::lround(static_cast<double>(marks.pulseGroups[static_cast<std::size_t>(c)].from) *
                        layout.patternTicks));
        const auto begin = score.events.begin();
        const auto at = std::lower_bound(begin, begin + score.eventCount, start,
                                         [](const ScoreEvent& ev, int t) { return ev.start < t; });
        if (at != begin + score.eventCount && at->start == start) {
            const int j = scorePosition(score, layout, static_cast<int>(at - begin));
            if (j < layout.events && !layout.joins[static_cast<std::size_t>(at - begin)]) {
                groups[static_cast<std::size_t>(j)] = true;
            }
        }
    }
    const auto nextBar = [&](int j) {
        do {
            ++j;
        } while (j < layout.events && event(j).start % layout.barTicks != 0);
        return j;
    };
    for (int first = 0; first < layout.events;) {
        int barEnd = nextBar(first);
        while (barEnd < layout.events) {
            const int next = nextBar(barEnd);
            if (x(next) - x(first) > width) { break; }
            barEnd = next;
        }
        for (int from = first; from < barEnd;) {
            int end = from;
            do {
                int next = end + 1;
                while (next < barEnd && !groups[static_cast<std::size_t>(next)]) {
                    ++next;
                }
                if (x(next) - x(from) > width) {
                    if (end > from) { break; }
                    next = from + 1;
                    while (next < barEnd && x(next + 1) - x(from) <= width) {
                        ++next;
                    }
                    while (next > from + 1 && next < barEnd &&
                           event(next).slot == event(next - 1).slot) {
                        --next;
                    }
                    end = next;
                    break;
                }
                end = next;
            } while (end < barEnd);
            out.pages[static_cast<std::size_t>(out.count++)] = {from, end, tick(end), x(from),
                                                                x(end) - x(from)};
            from = end;
        }
        first = barEnd;
    }
}

int scorePage(const ScorePages& pages, int loopTick)
{
    for (int p = 0; p < pages.count; ++p) {
        if (loopTick < pages.pages[static_cast<std::size_t>(p)].to) { return p; }
    }
    return pages.count > 0 ? pages.count - 1 : -1;
}

int currentScorePage(const Score& score,
                     const Pattern& pattern,
                     const ScoreLayout& layout,
                     const ScorePages& pages,
                     int loopTick,
                     int sounding)
{
    const int timed = scorePage(pages, loopTick);
    if (timed < 0 || sounding < 0) { return timed; }
    int nearest = -1;
    for (int i = score.eventOf[static_cast<std::size_t>(sounding)];
         i < score.eventCount && score.events[static_cast<std::size_t>(i)].slot == sounding; ++i) {
        if (!score.events[static_cast<std::size_t>(i)].sounds(pattern)) { continue; }
        const int position = scorePosition(score, layout, i);
        if (position >= layout.events) { continue; }
        const auto& current = pages.pages[static_cast<std::size_t>(timed)];
        if (position >= current.first && position < current.end) { return timed; }
        for (int p = 0; p < pages.count; ++p) {
            const auto& page = pages.pages[static_cast<std::size_t>(p)];
            if (position < page.first || position >= page.end) { continue; }
            if (nearest < 0 || std::abs(p - timed) < std::abs(nearest - timed)) { nearest = p; }
            break;
        }
    }
    return nearest >= 0 ? nearest : timed;
}

void PageTurn::select(int page, bool reset)
{
    if (reset) {
        pages = {page, -1};
        front = 0;
        mix = 1.0F;
    }
    else if (page != pages[static_cast<std::size_t>(front)]) {
        const int other = 1 - front;
        if (page == pages[static_cast<std::size_t>(other)]) {
            front = other;
            mix = 1.0F - mix;
        }
        else {
            if (mix >= 0.5F) { front = other; }
            pages[static_cast<std::size_t>(front)] = page;
            mix = 0.0F;
        }
    }
}

void PageTurn::advance(float elapsed, float fps, bool ready)
{
    if (!ready || mix >= 1.0F) { return; }
    constexpr float kRefreshes = 3.0F;
    mix = std::min(1.0F, mix + (fps > 0.0F ? elapsed * fps : 1.0F) / kRefreshes);
}

namespace {

[[nodiscard]] bool inactiveGrouping(const Params& p, const Grouping& entered)
{ return p.scampSelected() && !p.playsScamp() && entered.bar.pulses() > 0; }

[[nodiscard]] bool groupLeaf(const Tree& tree, int node)
{
    const auto i = static_cast<std::size_t>(node);
    return tree.nodes[i].firstChild == 0 || tree.role[i] == Role::Pulse ||
           tree.role[tree.nodes[i].firstChild] == Role::Pulse;
}

[[nodiscard]] int firstBar(const Tree& tree)
{
    int bar = 0;
    for (Node at = tree.nodes[0]; at.firstChild != 0 && tree.role[at.firstChild] == Role::Bar;
         at = tree.nodes[static_cast<std::size_t>(bar)]) {
        bar = at.firstChild;
    }
    return bar;
}

void addGroupBlocks(const Tree& tree,
                    int node,
                    int level,
                    double from,
                    double scale,
                    GroupLayout& out)
{
    if (groupLeaf(tree, node)) { return; }
    out.rows = std::max(out.rows, level + 1);
    const Node parent = tree.nodes[static_cast<std::size_t>(node)];
    for (int child = parent.firstChild; child < parent.firstChild + parent.childCount; ++child) {
        const double to = from + tree.span[static_cast<std::size_t>(child)] * scale;
        out.blocks.push_back(GroupBlock{level, from, to});
        addGroupBlocks(tree, child, level + 1, from, scale, out);
        from = to;
    }
}

std::string structureOf(const Tree& tree, int node, double pulses)
{
    if (groupLeaf(tree, node)) {
        return std::to_string(std::lround(tree.span[static_cast<std::size_t>(node)] * pulses));
    }
    constexpr std::string_view kTimes = "×";
    const Node at = tree.nodes[static_cast<std::size_t>(node)];
    std::vector<std::string> parts;
    for (int child = at.firstChild; child < at.firstChild + at.childCount; ++child) {
        parts.push_back(structureOf(tree, child, pulses));
    }
    const auto has = [](const std::string& part, std::string_view op) {
        return part.find(op) != std::string::npos;
    };
    if (parts.size() == 1) { return parts.front(); }
    if (std::all_of(parts.begin(), parts.end(),
                    [&](const std::string& part) { return part == parts.front(); })) {
        const std::string& part = parts.front();
        return std::to_string(parts.size()).append(kTimes) +
               (has(part, "+") ? "(" + part + ")" : part);
    }
    std::string out;
    for (const std::string& part : parts) {
        if (!out.empty()) { out += '+'; }
        out += has(part, "+") || has(part, kTimes) ? "(" + part + ")" : part;
    }
    return out;
}

[[nodiscard]] std::string barStructure(const Tree& tree, const Params& p)
{
    const int bar = firstBar(tree);
    return structureOf(tree, bar, p.beats * p.rate / tree.span[static_cast<std::size_t>(bar)]);
}

}  // namespace

GroupLayout groupBlocks(const Tree& drawn, const Params& p, const Grouping& entered)
{
    GroupLayout out;
    out.inactive = inactiveGrouping(p, entered);
    out.barPulses = out.inactive ? entered.bar.pulses() : p.beats * p.rate;
    Tree preview;
    if (out.inactive) {
        preview.clear();
        preview.scampBar(0, entered.bar);
    }
    const Tree& tree = out.inactive ? preview : drawn;
    const int bar = firstBar(tree);
    if (groupLeaf(tree, bar)) { out.blocks.push_back({0, 0.0, 1.0}); }
    else {
        addGroupBlocks(tree, bar, 0, 0.0, 1.0 / tree.span[static_cast<std::size_t>(bar)], out);
    }
    return out;
}

std::string groupingTip(const Tree& tree, const Params& p, const Grouping& entered, bool brief)
{
    std::string text;
    const bool inactive = inactiveGrouping(p, entered);
    if (p.scampSelected() && !entered.text.empty()) {
        text = "Grouping: ";
        for (const char c : entered.text) {
            if (c == '*') { text += "×"; }
            else {
                text += c;
            }
        }
        if (inactive) { text += " (inactive)\n"; }
    }
    if (!p.playsScamp()) { text += "Barlow: " + barStructure(tree, p); }
    if (!brief) {
        if (inactive) { text += "\nBarlow plays until the grouping fits the bar."; }
        text += p.scampSelected() ? "\nClick to edit this channel's grouping."
                                  : "\nThe blocks show how Barlow divides the bar."
                                    "\nTo edit, switch to SCAMP beside Pulses.";
    }
    return text;
}

std::string barlowGrouping(int beats, int rate)
{
    const Params p{.beats = beats, .bars = 1, .rate = rate};
    const auto scratch = std::make_unique<Scratch>();
    Pattern pattern;
    compose(p, *scratch, pattern);
    return barStructure(scratch->tree, p);
}

}  // namespace groover
