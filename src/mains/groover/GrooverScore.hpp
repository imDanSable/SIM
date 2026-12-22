#pragma once

#include "GrooverBrain.hpp"
#include "GrooverScoreGlyphs.hpp"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace groover {

inline constexpr int kScoreTicks = 241920;
static_assert(kMaxPatternBeats * 3 % 8 == 0);
inline constexpr int kMaxTiedBreves = kMaxPatternBeats * 3 / 8 - 1;
inline constexpr int kMaxEngravedEvents = kMaxSlots + 3 + kMaxTiedBreves;
inline constexpr int kMaxScoreEvents = 3 * kMaxEngravedEvents;

struct ScoreEvent {
    int start;
    int length;
    std::int8_t value;
    bool tied;
    std::uint16_t slot;
    std::uint8_t dots = 0;
    bool rest = false;
    bool bar = false;

    [[nodiscard]] bool sounds(const Pattern& pattern) const
    { return !rest && pattern.on[slot]; }
};

[[nodiscard]] inline int scoreValue(const ScoreEvent& event, int clockNote)
{
    const int value = event.value + clockNote + 1;
    return event.bar ? std::clamp(value, -1, 0) : value;
}

[[nodiscard]] inline const ScoreGlyphBounds& scoreRestGlyph(int value)
{ return kScoreRestGlyphs[static_cast<std::size_t>(value + 1)]; }

[[nodiscard]] constexpr std::size_t scoreHead(int value)
{ return static_cast<std::size_t>(std::min(value, 2) + 1); }

[[nodiscard]] inline bool scoreStemmed(int value)
{ return value > 0; }

[[nodiscard]] inline int scoreBeams(int value)
{ return std::max(0, value - 2); }

struct ScoreTuplet {
    std::uint16_t first;
    std::uint16_t last;
    std::uint8_t number;
    std::uint8_t normal;
};

struct Score {
    int eventCount = 0;
    int tupletCount = 0;
    std::array<ScoreEvent, kMaxScoreEvents> events;
    std::array<ScoreTuplet, kMaxScoreEvents> tuplets;
    std::array<std::uint16_t, kMaxSlots> eventOf;
};

void engrave(const Params& params,
             const Scratch& scratch,
             const Pattern& pattern,
             std::optional<Loop> rests,
             Score& out,
             int clockNote = 1);

void applyDurations(const Pattern& pattern, Score& score, bool collated);

inline constexpr float kScoreSpace = 4.0F;
inline constexpr float kScoreFontSize = 4.0F * kScoreSpace;
inline constexpr float kScoreGlyphScale = kScoreFontSize / kScoreFontUnits;
inline constexpr float kScoreStaffY = 44.0F;
inline constexpr float kScoreStem = 3.5F * kScoreSpace;
inline constexpr float kScoreBeamPitch = 0.75F * kScoreSpace;
inline constexpr float kScoreBracketRise = 1.2F * kScoreSpace;
inline constexpr float kScoreBracketStep = 1.8F * kScoreSpace;

[[nodiscard]] constexpr float scoreHeadWidth(int value)
{ return static_cast<float>(kScoreHeadGlyphs[scoreHead(value)].advance) * kScoreGlyphScale; }

inline constexpr float kScoreHead = scoreHeadWidth(2);
inline constexpr float kScoreBeatAdvance = 4.0F * kScoreSpace;
inline constexpr float kScoreMinAdvance = 1.8F * kScoreSpace;
inline constexpr float kScoreBarGap = 1.5F * kScoreSpace;
inline constexpr float kScoreBeforeBar = kScoreHead + kScoreBarGap;

[[nodiscard]] inline float scoreDotX(float glyphRight, int dot)
{ return glyphRight + (0.35F + 0.6F * dot) * kScoreSpace; }

[[nodiscard]] inline float scoreStemTop(int beams)
{ return kScoreStaffY - kScoreStem - kScoreBeamPitch * static_cast<float>(std::max(0, beams - 2)); }

inline constexpr float kScoreGroupY = kScoreStaffY + 2.5F * kScoreSpace;
inline constexpr float kScoreGroupGap = 1.25F * kScoreSpace;
inline constexpr float kScoreGroupInnerGap = kScoreSpace;
inline constexpr float kScoreGroupRoom = 3.0F * kScoreSpace;
inline constexpr float kScoreGroupDigits = 2.0F * kScoreSpace;
inline constexpr float kScoreGroupLabel = 1.0F * kScoreSpace;
inline constexpr int kMaxScoreGroups = 4 * kMaxBarPulses + 1;

template <typename Fn>
void forEachGroup(const Params& params, Fn fn)
{
    int pulse = 0;
    for (int bar = 0; bar < params.bars; ++bar) {
        params.grouping.forEachGroupSize([&](int size) {
            fn(pulse, size);
            pulse += size;
        });
    }
}

struct ScoreGroupBar {
    float x0;
    float x1;
    int size;
    bool opens;
    bool closes;
};

struct ScoreBarline {
    int before;
    float x;
};

struct ScoreLayout {
    std::array<float, kMaxScoreEvents> x;
    float width = 0.0F;
    int loopFrom = 0;
    int loopTicks = 1;
    int patternTicks = 1;
    int first = 0;
    int events = 0;
    std::bitset<kMaxScoreEvents> joins;
    std::array<std::uint8_t, kMaxScoreEvents> nest;
    int barTicks = kScoreTicks;
    std::array<ScoreBarline, 5> barlines;
    int barlineCount = 0;
    std::optional<float> loopEnd;
    std::array<ScoreGroupBar, kMaxScoreGroups> groups;
    int groupCount = 0;
};

void layoutScoreGroups(const Score& score, const Params& params, ScoreLayout& out);

[[nodiscard]] inline int scoreEvent(const Score& score, const ScoreLayout& layout, int j)
{ return (layout.first + j) % score.eventCount; }

[[nodiscard]] inline int scorePosition(const Score& score, const ScoreLayout& layout, int i)
{ return (i - layout.first + score.eventCount) % score.eventCount; }

enum class ScoreBeamKind { Joined, RightStub, LeftStub };

struct ScoreBeam {
    int first;
    int last;
    ScoreBeamKind kind;
};

struct ScoreBeamGroup {
    struct Note {
        int position;
        int levels;
    };
    std::array<Note, kMaxScoreEvents> notes;
    int count = 0;
    int end = 0;
    int levels = 0;

    [[nodiscard]] std::optional<int> flag() const;
    [[nodiscard]] std::optional<ScoreBeam> beam(int level, int from) const;
};

void groupScoreBeams(const Score& score,
                     const Pattern& pattern,
                     const ScoreLayout& layout,
                     int clockNote,
                     int first,
                     int last,
                     ScoreBeamGroup& out);

inline void layoutScore(const Score& score,
                        const Pattern& pattern,
                        const Params& params,
                        const Loop& loop,
                        ScoreLayout& out,
                        bool groupBars = true)
{
    out.barTicks = params.beats * kScoreTicks;
    const Loop ticks = loop.ticks(params.bars * out.barTicks);
    out.patternTicks = ticks.patternLength;
    out.loopFrom = ticks.first;
    out.loopTicks = ticks.length;
    const int n = score.eventCount;
    const auto event = [&score](int i) -> const ScoreEvent& {
        return score.events[static_cast<std::size_t>(i)];
    };
    const auto inLoop = [&out](int tick) {
        return (tick - out.loopFrom + out.patternTicks) % out.patternTicks;
    };
    out.first = 0;
    while (out.first < n && event(out.first).start < out.loopFrom) {
        ++out.first;
    }
    out.first %= std::max(n, 1);
    out.events = 0;
    while (out.events < n &&
           inLoop(event(scoreEvent(score, out, out.events)).start) < out.loopTicks) {
        ++out.events;
    }
    const auto natural = [&event](int i) {
        return std::max(kScoreMinAdvance,
                        kScoreBeatAdvance * std::exp2(-0.5F * static_cast<float>(event(i).value)));
    };
    const auto barStart = [&](int i) { return i > 0 && event(i).start % out.barTicks == 0; };
    std::array<int, kMaxScoreEvents> unit;
    int smallest = 0;
    int next = 0;
    if (params.grouping.pulses() > 0) {
        const int pulseTicks = kScoreTicks / params.rate;
        smallest = groupBars ? out.barTicks : 0;
        forEachGroup(params, [&](int pulse, int size) {
            if (groupBars && pulse < params.grouping.pulses()) {
                smallest = std::min(smallest, size * pulseTicks);
            }
            for (; next < n && event(next).start < (pulse + size) * pulseTicks; ++next) {
                unit[static_cast<std::size_t>(next)] = pulse;
            }
        });
    }
    for (int i = next; i < n; ++i) {
        unit[static_cast<std::size_t>(i)] =
            event(i).start /
            (kScoreTicks / (params.groupingMode == GroupingMode::Scamp ? params.rate : 1));
    }
    for (int t = 0; t < score.tupletCount; ++t) {
        const ScoreTuplet& tuplet = score.tuplets[static_cast<std::size_t>(t)];
        for (int i = tuplet.first; i <= tuplet.last; ++i) {
            unit[static_cast<std::size_t>(i)] = unit[static_cast<std::size_t>(tuplet.first)];
        }
    }
    const auto inGroup = [&](int i) {
        const ScoreEvent& ev = event(i);
        return pattern.on[ev.slot] && !event(score.eventOf[ev.slot]).rest;
    };
    out.joins.reset();
    for (int i = 1; i < n; ++i) {
        out.joins[static_cast<std::size_t>(i)] =
            inGroup(i) && inGroup(i - 1) &&
            unit[static_cast<std::size_t>(i)] == unit[static_cast<std::size_t>(i - 1)] &&
            !barStart(i);
    }
    const auto joinsNote = [&](int j, int direction) {
        const int value = std::min<int>(event(scoreEvent(score, out, j)).value, 2);
        for (int p = j + direction; p >= 0 && p < out.events; p += direction) {
            const int join = scoreEvent(score, out, direction > 0 ? p : p + 1);
            if (!out.joins[static_cast<std::size_t>(join)]) { return false; }
            const ScoreEvent& ev = event(scoreEvent(score, out, p));
            if (ev.sounds(pattern)) { return ev.value >= value; }
        }
        return false;
    };
    out.width = 0.0F;
    for (int j = 0; j < out.events; ++j) {
        const int i = scoreEvent(score, out, j);
        out.x[static_cast<std::size_t>(i)] = out.width;
        const bool isolated = event(i).sounds(pattern) && !joinsNote(j, -1) && !joinsNote(j, 1);
        const float dots = 0.8F * kScoreSpace * event(i).dots;
        const float rest =
            std::max(2.25F * kScoreSpace,
                     scoreRestGlyph(scoreValue(event(i), 2)).advance * kScoreGlyphScale +
                         0.5F * kScoreSpace);
        const float ink = (!event(i).sounds(pattern) ? rest
                           : isolated                ? kScoreHead + 2.0F * kScoreSpace
                                                     : kScoreMinAdvance) +
                          dots;
        const bool boundary =
            j + 1 == out.events || event(scoreEvent(score, out, j + 1)).start % out.barTicks == 0;
        const float room =
            boundary ? kScoreBeforeBar + (isolated ? kScoreSpace : 0.0F) + dots : ink;
        const float groups = smallest > 0 ? kScoreGroupRoom * static_cast<float>(event(i).length) /
                                                static_cast<float>(smallest)
                                          : 0.0F;
        out.width += std::max({natural(i), ink, room, groups});
    }
    out.barlineCount = 0;
    out.loopEnd.reset();
    if (out.events > 0) {
        const bool endsBar = (out.loopFrom + out.loopTicks) % out.barTicks == 0;
        if (out.loopTicks < out.patternTicks || !endsBar) {
            out.loopEnd = out.width - 0.5F * kScoreBarGap;
        }
        if (out.loopFrom % out.barTicks == 0) {
            out.barlines[static_cast<std::size_t>(out.barlineCount++)] = {0, -0.5F * kScoreBarGap};
        }
        for (int j = 1; j < out.events; ++j) {
            const int i = scoreEvent(score, out, j);
            if (event(i).start % out.barTicks == 0) {
                out.barlines[static_cast<std::size_t>(out.barlineCount++)] = {
                    j, out.x[static_cast<std::size_t>(i)] - 0.5F * kScoreBarGap};
            }
        }
        if (endsBar) {
            out.barlines[static_cast<std::size_t>(out.barlineCount++)] = {
                out.events, out.width - 0.5F * kScoreBarGap};
            if (out.loopEnd) {
                out.width += kScoreSpace;
                *out.loopEnd += kScoreSpace;
            }
        }
    }
    for (int t = 0; t < score.tupletCount; ++t) {
        int height = 1;
        for (int k = t - 1; k >= 0 && score.tuplets[static_cast<std::size_t>(k)].first >=
                                          score.tuplets[static_cast<std::size_t>(t)].first;
             --k) {
            height = std::max(height, out.nest[static_cast<std::size_t>(k)] + 1);
        }
        out.nest[static_cast<std::size_t>(t)] = static_cast<std::uint8_t>(height);
    }
    out.groupCount = 0;
    if (groupBars) { layoutScoreGroups(score, params, out); }
}

struct ScorePage {
    int first = 0;
    int end = 0;
    int to = 0;
    float left = 0.0F;
    float width = 0.0F;
};

[[nodiscard]] inline std::optional<ScoreGroupBar> scoreGroupPart(const ScoreGroupBar& bar,
                                                                 const ScorePage& page)
{
    const float right = page.left + page.width;
    const float x0 = std::max(bar.x0, page.left);
    const float x1 = std::min(bar.x1, right);
    if (x0 >= x1) { return std::nullopt; }
    return ScoreGroupBar{x0 - page.left, x1 - page.left, bar.size, bar.opens && bar.x0 >= page.left,
                         bar.closes && bar.x1 <= right};
}

struct GroupBlock {
    int level;
    double from;
    double to;
};

struct GroupLoop {
    int start;
    int end;
    float betweenAlpha = 1.0F;
    float outsideAlpha = 1.0F;

    GroupLoop(const Loop& loop, int beats)
        : start(loop.first % beats),
          end(loop.length ? (loop.first + loop.length - 1) % beats + 1 : beats)
    {
        if (loop.length > 0 && loop.length < beats) {
            constexpr float kDim = 0.2F;
            if (start > end) { betweenAlpha = kDim; }
            else {
                outsideAlpha = kDim;
            }
        }
    }
};

struct GroupRows {
    static constexpr float kStroke = 0.8F;
    static constexpr float kGap = 1.5F;

    float gap;
    float height;

    GroupRows(float panelHeight, int rows)
        : gap(std::min(kGap, panelHeight / (2.0F * static_cast<float>(rows)))),
          height((panelHeight + gap) / static_cast<float>(rows) - gap)
    {
    }

    [[nodiscard]] static float digitHeight(float fontSize)
    { return 0.72F * fontSize; }

    [[nodiscard]] bool fitsHeight(float fontSize) const
    { return digitHeight(fontSize) + kStroke <= height; }

    [[nodiscard]] static float inset(float width)
    { return std::min(kGap, width * 0.5F); }

    [[nodiscard]] static bool fitsWidth(float width, float labelWidth)
    { return labelWidth + kStroke + inset(width) <= width; }
};

struct GroupLayout {
    std::vector<GroupBlock> blocks;
    int rows = 1;
    int barPulses = 0;
    bool inactive = false;

    [[nodiscard]] int pulsesIn(const GroupBlock& block) const
    { return static_cast<int>(std::lround((block.to - block.from) * barPulses)); }
};

[[nodiscard]] GroupLayout groupBlocks(const Tree& tree, const Params& p, const Grouping& entered);
[[nodiscard]] std::string groupingTip(const Tree& tree,
                                      const Params& p,
                                      const Grouping& entered,
                                      bool brief);

struct ScorePages {
    std::array<ScorePage, kMaxScoreEvents> pages;
    int count = 0;
};

struct ScoreFit {
    float scale = 1.0F;
    float offsetY = 0.0F;
    float groupY = kScoreGroupY;
};

[[nodiscard]] ScoreFit fitScore(const Score& score,
                                const Pattern& pattern,
                                const ScoreLayout& layout,
                                const ScorePages& pages,
                                int clockNote,
                                float height,
                                float largest = 1.0F);

[[nodiscard]] float scoreBarRestX(const ScoreLayout& layout, int p, int value);

void paginateScore(const Score& score,
                   const ScoreLayout& layout,
                   const Marks& marks,
                   float width,
                   ScorePages& out);
[[nodiscard]] ScoreFit fitScorePages(const Score& score,
                                     const Pattern& pattern,
                                     const ScoreLayout& layout,
                                     const Marks& marks,
                                     int clockNote,
                                     float width,
                                     float pinned,
                                     float height,
                                     float largest,
                                     ScorePages& out);
[[nodiscard]] int scorePage(const ScorePages& pages, int loopTick);
[[nodiscard]] int currentScorePage(const Score& score,
                                   const Pattern& pattern,
                                   const ScoreLayout& layout,
                                   const ScorePages& pages,
                                   int loopTick,
                                   int sounding);

struct PageTurn {
    std::array<int, 2> pages{-1, -1};
    int front = 0;
    float mix = 1.0F;

    void select(int page, bool reset);
    void advance(float elapsed, float fps, bool ready);
};

}  // namespace groover
