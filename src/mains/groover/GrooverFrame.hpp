#pragma once

#include "../../helpers/Changed.hpp"
#include "Groover.hpp"
#include "GrooverScore.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace groover {

inline constexpr float kGlowFade = 0.15F;

inline float fadeGlow(float level, float seconds)
{ return std::max(0.0F, level - seconds / kGlowFade); }

struct GateGlow {
    float follow(bool high, std::int64_t gateAt, float seconds)
    {
        const bool started = gateAt_.take(gateAt) && gateAt >= 0;
        level_ = high || started ? 1.0F : fadeGlow(level_, seconds);
        return level_;
    }

   private:
    helper::Changed<std::int64_t> gateAt_{-1};
    float level_ = 0.0F;
};

template <std::size_t N>
struct Glow {
    std::array<float, N> level{};
    Params params{.beats = 0};

    void fade(const Params& playing, float seconds)
    {
        if (playing != params) {
            level = {};
            params = playing;
        }
        for (float& glow : level) {
            glow = fadeGlow(glow, seconds);
        }
    }
};

struct DisplayFrame {
    struct Input {
        int channel = 0;
        int voices = 0;
        bool adopted = false;
        Params playing{.beats = 0};
        Params next{.beats = 0};
        Loop nextLoop{};
        GrooverObservation::Bypass swingBypass = GrooverObservation::Bypass::Off;
        Groover::DisplayVoice voice{};
        Groover::SkipMask skipped{};
        Groover::GateStarts starts{};
        float seconds = 0.0F;
        helper::VoiceMask gates{};
        Groover::ClockNote clockNote = Groover::ClockNote::Quarter;
        bool durations = true;
        bool rests = true;
        bool groups = true;
        bool score = true;
        bool playSync = false;
        bool skipsShown = true;
    };

    struct Built {
        Params params{.beats = 0};
        Pattern pattern;
        Marks marks;
        Tree tree;
        Score score;
        ScoreLayout layout;
        bool durations = true;
        std::optional<Loop> rests;
        Groover::ClockNote clockNote = Groover::ClockNote::Quarter;
        bool engraved = true;

        [[nodiscard]] int treePoints() const
        {
            const bool wholeBar =
                params.grouping.pulses() > 0 && tree.pulseGroupCount == params.bars;
            return tree.nodeCount + (wholeBar ? params.bars : 0);
        }

        bool build(const Params& wanted,
                   Scratch& scratch,
                   bool withDurations,
                   std::optional<Loop> collated,
                   Groover::ClockNote note,
                   bool withScore);
    };

    Built playing;
    Built next;
    bool pending = false;
    int channel = -1;
    bool shown = false;
    bool changed = false;
    Loop loop;
    Loop nextLoop;
    int sounding = -1;
    Glow<kMaxSlots> glow;
    std::vector<int> lit;
    int patternBeat = -1;
    float hand = 0.0F;
    Groover::SkipMask struck{};
    Groover::ClockNote clockNote = Groover::ClockNote::Quarter;
    bool groups = true;
    GrooverObservation::Bypass swingBypass = GrooverObservation::Bypass::Off;
    float beatMs = 0.0F;
    int skips = 0;
    int skipAllowance = 0;

    bool follow(const Input& input, float sampleRate);
    [[nodiscard]] const Built& drawn() const
    { return pending ? next : playing; }
    [[nodiscard]] int barPulses() const
    { return drawn().params.beats * drawn().params.rate; }
    [[nodiscard]] bool groupingEditable() const
    { return shown && drawn().params.groupingMode == GroupingMode::Scamp; }
    [[nodiscard]] Groover::TimeSignature scoreSignature(Groover::ClockNote note) const
    {
        const Params& p = drawn().params;
        return Groover::timeSignature(p.beats, p.rate, note);
    }
    [[nodiscard]] Groover::TimeSignature scoreSignature() const
    { return scoreSignature(clockNote); }
    [[nodiscard]] std::string liveCount(int param, bool brief = false) const;
    [[nodiscard]] int scoreSlot(int slot) const;
    [[nodiscard]] int scoreSounding() const
    { return scoreSlot(sounding); }
    [[nodiscard]] int litSlot(bool everySlot) const;
    [[nodiscard]] int scoreTick() const;
    [[nodiscard]] bool struckSlot(int slot) const;
    [[nodiscard]] Groover::SkipMask shownStrikes(bool skipsShown) const
    { return skipsShown ? struck : Groover::SkipMask{}; }

   private:
    Scratch scratch_;
    Groover::GateStarts starts_{};
    int struckCursor_ = 0;
    int struckBeats_ = 0;

    [[nodiscard]] int soundingSlot(bool gate, int cursor) const;
};

DisplayFrame::Input displayInput(Groover& module, int channel);
inline DisplayFrame::Input displayInput(Groover& module)
{ return displayInput(module, module.shownLayer()); }

inline constexpr int kPageBeats = 8;

struct SlotTurn {
    float start;
    float end;
    float plain;
    int slot;
    bool struck = false;
    bool unplayed = false;
    bool operator==(const SlotTurn&) const = default;
};

struct TimelineRow {
    struct Beat {
        float start;
        float end;
        int loopBeat;
        int playingBeat;
        bool operator==(const Beat&) const = default;
    };
    DisplayFrame frame;
    std::vector<Beat> beats;
    std::vector<SlotTurn> slots;
    std::vector<SlotTurn> playing;
    int sounding = -1;
    std::vector<int> lit;

    bool follow(const DisplayFrame::Input& input, const Groover::DisplayVoice& clock);
    [[nodiscard]] bool startsBar(const Beat& beat) const
    { return frame.nextLoop.at(beat.loopBeat) % frame.drawn().params.beats == 0; }

   private:
    std::vector<Beat> walked_;
    float now_ = 0.0F;
    float width_ = 1.0F;
    Groover::DisplayVoice voice_{};
    Groover::DisplayVoice clock_{};

    float walk(const DisplayFrame::Input& input, const Groover::DisplayVoice& clock);
    void place(bool preview, std::vector<SlotTurn>& turns);
};

[[nodiscard]] inline int timelinePage(const Groover::DisplayVoice& clock)
{ return clock.beats / kPageBeats; }
[[nodiscard]] inline float timelineHand(const Groover::DisplayVoice& clock)
{ return static_cast<float>(clock.beats % kPageBeats) + clock.within(); }

[[nodiscard]] constexpr bool usesRows(Groover::PatternView view, bool multi)
{
    using View = Groover::PatternView;
    return view == View::Timeline || view == View::Score || (multi && view == View::Swing);
}

struct Timeline {
    std::vector<TimelineRow> rows;
    PageTurn turn;
    float hand = -1.0F;

    Timeline()
    { turn.select(0, true); }
    bool follow(Groover& module, const DisplayFrame::Input& shown);

   private:
    std::vector<DisplayFrame::Input> inputs_;
};

[[nodiscard]] int timelineRowAt(float y, float height, std::size_t count);

[[nodiscard]] Rect channelCell(Rect area, std::size_t count, std::size_t channel);
[[nodiscard]] int channelAt(Rect area, std::size_t count, Vec point);

[[nodiscard]] constexpr bool samePatternCell(int first, int second)
{ return first >= 0 && first == second; }

[[nodiscard]] const char* legendFigure(const Groover* module) noexcept;

[[nodiscard]] constexpr bool scoreShown(Groover::PatternView view, bool row, bool switchedOn)
{ return view == Groover::PatternView::Score ? row : switchedOn; }

[[nodiscard]] constexpr Groover::PatternView viewAt(float x, float pad, float gap, float glyph)
{
    return static_cast<Groover::PatternView>(std::clamp(
        static_cast<int>((x - pad + 0.5F * gap) / (glyph + gap)), 0, Groover::kPatternViews - 1));
}

[[nodiscard]] constexpr bool hasHangingGates(Groover::PatternView view)
{ return view == Groover::PatternView::Tree || view == Groover::PatternView::Swing; }

[[nodiscard]] constexpr bool listedIn(Groover::PatternView view,
                                      Groover::DisplayFeature feature,
                                      bool multi = false)
{
    using Feature = Groover::DisplayFeature;
    using View = Groover::PatternView;
    if (feature > Feature::Score) { return true; }
    if (feature == Feature::EverySlot) { return view == View::Tree; }
    if (view == View::Score) { return feature == Feature::Skips; }
    if (view == View::Polygon) {
        return feature == Feature::Silenced || feature >= Feature::Playhead;
    }
    if (view == View::Swing) {
        return (!multi && feature == Feature::PulseGroups) || feature == Feature::Silenced ||
               feature == Feature::Playhead || feature == Feature::Score;
    }
    if (view == View::Tree) {
        return (feature >= Feature::PlayProbability && feature <= Feature::Spread) ||
               feature >= Feature::Rank;
    }
    const bool outerArc = feature >= Feature::Ratchets && feature <= Feature::Tuplets;
    return view == View::Circular || !outerArc;
}

template <typename Fn>
void forEachOnset(const DisplayFrame::Built& built, Fn fn)
{
    built.tree.forEachStraightStart([&](int slot, double straight, double width) {
        const auto j = static_cast<std::size_t>(slot);
        fn(j, static_cast<float>(straight), built.pattern.start[j], static_cast<float>(width));
    });
}

[[nodiscard]] constexpr float bracketGap(float angle, float gap)
{ return std::min(gap, 0.25F * angle); }

enum class TreeBranch : std::uint8_t { Hidden, Bar, Group, Split, Pulses, Tuplet, Hit };

struct TreePoint {
    Vec at;
    int parent = -1;
    TreeBranch branch = TreeBranch::Hidden;
};
using TreeLayout = std::array<TreePoint, kMaxNodes>;

[[nodiscard]] int treeSlot(const Tree& tree, int node);

void layOutTree(const DisplayFrame::Built& built,
                bool shortenedShown,
                bool restsShown,
                Rect area,
                TreeLayout& out);

struct TreeGlow : Glow<kMaxNodes> {
    void follow(const DisplayFrame& frame, const TreeLayout& layout, bool everySlot, float seconds);
};

[[nodiscard]] float slotWidth(const Pattern& pattern, std::size_t slot);
[[nodiscard]] float straightGateWidth(float gate, float swungWidth, float straightWidth);

[[nodiscard]] float plainEnd(const Params& params, const Pattern& pattern, std::size_t slot);

struct SelectionWindow {
    float top;
    float size;
};
[[nodiscard]] std::optional<SelectionWindow> selectionWindow(const Marks& marks);

[[nodiscard]] float spreadCut(float start, float end, float plain, float spread);

}  // namespace groover
