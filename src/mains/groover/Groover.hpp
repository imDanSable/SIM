#pragma once

#include "../../helpers/Latest.hpp"
#include "../../helpers/RadioSwitches.hpp"
#include "../../helpers/VoiceMask.hpp"
#include "../../plugin.hpp"
#include "../../topology/Connectable.hpp"
#include "GrooverBrain.hpp"
#include "GrooverObservation.hpp"
#include "GrooverPorts.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>

namespace groover {
struct DisplayFrame;
}

struct Groover : Main<Groover>, GrooverPorts {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::Groover;

    enum class SyncUpdate { Beat = 0, Pattern = 1 };
    enum class ResetMode { NextClock = 0, Instant = 1 };

    static constexpr int kFollowClock = 0;

    int polyphony = kFollowClock;
    SyncUpdate syncUpdate = SyncUpdate::Beat;
    ResetMode resetMode = ResetMode::Instant;
    bool playSync = false;
    enum class RankReroll { Replay = 0, Fresh = 1, Frozen = 2 };
    groover::RankOperator rankOperator = groover::RankOperator::Gaussian;
    RankReroll rankReroll = RankReroll::Replay;

    enum class ClockNote { Half = 0, Quarter = 1, Eighth = 2 };
    ClockNote clockNote = ClockNote::Quarter;

    static inline bool flapOpenByDefault = false;
    static inline bool pickerOpenByDefault = false;
    bool flapOpen = flapOpenByDefault;
    bool pickerOpen = pickerOpenByDefault;
    void storePanelDefault() const override
    {
        flapOpenByDefault = flapOpen;
        pickerOpenByDefault = pickerOpen;
    }
    enum class PatternView {
        Circular = 0,
        Timeline = 1,
        Score = 2,
        Tree = 3,
        Polygon = 4,
        Swing = 5
    };
    static constexpr int kPatternViews = static_cast<int>(PatternView::Swing) + 1;
    struct View {
        const char* name;
        const char* figure;
    };
    static constexpr std::array<View, kPatternViews> kViews{{
        {"Circular", "circular"},
        {"Timeline", "timeline"},
        {"Score", "score"},
        {"Tree", "tree"},
        {"Polygon", "polygon"},
        {"Swing", "swing"},
    }};
    PatternView patternView = PatternView::Circular;
    [[nodiscard]] bool multiChannel() const
    { return multiViews_[static_cast<std::size_t>(patternView)]; }
    void toggleChannels()
    { multiViews_.flip(static_cast<std::size_t>(patternView)); }

    struct TimeSignature {
        int numerator;
        int denominator;
        bool operator==(const TimeSignature&) const = default;
    };
    static constexpr TimeSignature timeSignature(int beats, int rate, ClockNote note)
    {
        const int denominator = 2 << static_cast<int>(note);
        return rate == 3 ? TimeSignature{beats * 3, denominator * 2}
                         : TimeSignature{beats, denominator};
    }

    int pickedLayer = 0;
    std::array<std::string, kMaxVoices> channelNames;
    static constexpr std::size_t kNameLength = 8;
    [[nodiscard]] static std::string channelLabel(int layer, const std::string& name);
    [[nodiscard]] static std::string channelShortLabel(int layer, const std::string& name);
    [[nodiscard]] std::string channelHeading(int layer) const;
    [[nodiscard]] const groover::Grouping& grouping(int layer) const noexcept
    { return groupings_[static_cast<std::size_t>(layer)]; }
    [[nodiscard]] const groover::Grouping& groupingWithPreview(int layer) const noexcept;
    void previewGrouping(int layer, const groover::Grouping& value);
    void cancelGroupingPreview();
    void pickLayer(int layer)
    {
        pressLayer(layer, displayVoices(), rack::system::getTime());
        layerSwitches_.show(pickedLayer);
    }
    void followLayerButtons(double now = rack::system::getTime());
    [[nodiscard]] bool layerBlinking(int layer, double now = rack::system::getTime()) const;
    [[nodiscard]] int shownLayer() const noexcept;
    [[nodiscard]] groover::DisplayFrame& frame();
    [[nodiscard]] std::optional<float> knobCv(int paramId, int input, float value) const noexcept
    { return observation_.withCv(value, input, paramId / PARAMS_LEN); }

    static constexpr groover::SwingMode legacySwingMode(int position)
    {
        using enum groover::SwingMode;
        constexpr std::array kModes{Rank, HalfBeat, QuarterBeat, First, Inside};
        const auto i = static_cast<std::size_t>(position);
        return i < kModes.size() ? kModes[i] : Rank;
    }

    struct LayerValues {
        std::array<float, kLayerControls> params{};
        groover::Grouping grouping{};
        bool operator==(const LayerValues&) const = default;
    };
    using Layers = std::array<LayerValues, kMaxVoices>;
    [[nodiscard]] LayerValues layerValues(int layer);
    [[nodiscard]] LayerValues defaultValues() noexcept;
    void setLayers(helper::VoiceMask layers, const LayerValues& values);
    void setLayers(helper::VoiceMask layers, const Layers& values);
    void setGrouping(int layer, const groover::Grouping& grouping);
    enum class DisplayFeature {
        LengthRing,
        BaseVelocity,
        PlayProbability,
        Silenced,
        Spread,
        Ratchets,
        PulseGroups,
        Groups,
        Tuplets,
        Rank,
        Playhead,
        EverySlot,
        Skips,
        Score,
        ScoreGate,
        ScoreDurations,
        ScoreGroups,
        ScoreRests,
    };
    struct DisplayFeatureName {
        DisplayFeature feature;
        const char* key;
        const char* label;
    };
    static constexpr std::array<DisplayFeatureName, 18> kDisplayFeatures{{
        {DisplayFeature::LengthRing, "lengthRing", "Loop range"},
        {DisplayFeature::BaseVelocity, "baseVelocity", "Base velocity"},
        {DisplayFeature::PlayProbability, "skip", "Play probability"},
        {DisplayFeature::Silenced, "silenced", "Rests"},
        {DisplayFeature::Spread, "spread", "Shortened"},
        {DisplayFeature::Ratchets, "ratchets", "Ratchets"},
        {DisplayFeature::PulseGroups, "clusters", "Pulse groups"},
        {DisplayFeature::Groups, "groups", "Groups"},
        {DisplayFeature::Tuplets, "tuplets", "Tuplets"},
        {DisplayFeature::Rank, "rank", "Rank"},
        {DisplayFeature::Playhead, "playhead", "Playhead"},
        {DisplayFeature::EverySlot, "everySlot", "Light every slot"},
        {DisplayFeature::Skips, "skips", "Skipped slots"},
        {DisplayFeature::Score, "score", "Show score"},
        {DisplayFeature::ScoreGate, "scoreGate", "Show current gate indicator"},
        {DisplayFeature::ScoreDurations, "scoreFeel", "Show gate durations"},
        {DisplayFeature::ScoreGroups, "scoreGroups", "Show grouping bars"},
        {DisplayFeature::ScoreRests, "scoreRests", "Collate rests"},
    }};
    static constexpr bool shownByDefault(DisplayFeature feature)
    { return feature != DisplayFeature::ScoreDurations && feature != DisplayFeature::EverySlot; }
    static constexpr auto kPatternFeatures = static_cast<std::size_t>(DisplayFeature::Score);
    [[nodiscard]] bool displays(DisplayFeature feature) const noexcept
    { return displayShown_[static_cast<std::size_t>(feature)]; }
    void setDisplays(DisplayFeature feature, bool shown) noexcept
    { displayShown_[static_cast<std::size_t>(feature)] = shown; }
    bool takeAdoptedParams(int voice) noexcept
    { return adopted_[static_cast<std::size_t>(voice)].take(); }
    [[nodiscard]] groover::Params adoptedParams(int voice) const noexcept
    { return adopted_[static_cast<std::size_t>(voice)].value(); }
    using Values = GrooverObservation::Values;
    [[nodiscard]] Values resolve(int v) const noexcept;
    struct DisplayVoice {
        int cursor;
        int firstBeat;
        int loopBeats;
        int loopBeat;
        float elapsedSamples;
        float beatPeriod;
        int skips;
        int skipAllowance;
        int beats = 0;
        std::int64_t beatAt = 0;

        [[nodiscard]] float within() const noexcept
        { return beatPeriod > 0.0F ? std::clamp(elapsedSamples / beatPeriod, 0.0F, 1.0F) : 0.0F; }
    };
    [[nodiscard]] DisplayVoice displayVoice(int voice) const noexcept
    {
        const Voice& v = voices_[static_cast<std::size_t>(voice)];
        return {v.cursor,
                v.loop.first,
                v.loop.length,
                v.loopBeat,
                static_cast<float>(now_ - v.beatAt),
                v.beatPeriod,
                v.skips,
                v.skipAllowance,
                std::max(v.beats, 0),
                v.beatAt};
    }
    using GateStarts = std::array<std::uint32_t, groover::kMaxSlots>;
    [[nodiscard]] GateStarts displayStarts(int voice) const noexcept
    { return voices_[static_cast<std::size_t>(voice)].starts; }
    [[nodiscard]] std::int64_t displayGateAt(int voice) const noexcept
    { return voices_[static_cast<std::size_t>(voice)].gateAt; }
    using SkipMask = std::array<std::uint64_t, groover::kMaxSlots / 64>;
    [[nodiscard]] static bool skipped(const SkipMask& mask, int slot) noexcept
    { return ((mask[static_cast<std::size_t>(slot >> 6)] >> (slot & 63)) & 1U) != 0; }
    [[nodiscard]] SkipMask displaySkipped(int voice) const noexcept
    { return voices_[static_cast<std::size_t>(voice)].skipped; }
    [[nodiscard]] int displayVoices() const noexcept
    { return voiceCount_; }
    [[nodiscard]] helper::VoiceMask displayGates() const noexcept
    { return gates_; }

    Groover();
    ~Groover() override;

    void onPortChange(const PortChangeEvent&) override
    { noteStructureChange(); }
    json_t* dataToJson() override;
    void dataFromJson(json_t* root) override;
    void paramsFromJson(json_t* root) override;
    void fromJson(json_t* root) override;
    void onReset(const ResetEvent& event) override;

   private:
    friend class Main<Groover>;
    helper::RadioSwitches layerSwitches_{*this, PARAM_SELECT, kMaxVoices};
    std::array<double, kMaxVoices> refusedAt_{};
    void pressLayer(int layer, int voices, double now);
    void onMembersChange() override
    { observation_.bindMembers(chainMembers(ChainSide::Left), satellites()); }

    struct Voice {
        groover::Pattern pattern;
        groover::Params playing = kUnmade;
        groover::Params wanted = kUnmade;
        groover::Loop wantedLoop;
        groover::Loop loop{1, 0, 1};
        int beatsPerBar = 1;
        int loopBeat = -1;
        int patternBeat = 0;
        int cursor = 0;
        int skips = 0;
        int skipAllowance = 0;
        SkipMask skipped{};
        float gateEnd = 0.0F;
        std::int64_t beatAt = 0;
        std::int64_t gateAt = -1;
        std::int64_t clockEdgeAt = -1;
        float beatPeriod = 0.0F;
        std::uint32_t loopIndex = 0;
        std::uint32_t rankSeed = 0;
        int beats = -1;
        GateStarts starts{};
    };

    static constexpr groover::Params kUnmade{.beats = 0};

    void route(const ProcessArgs& args, Notices notices);
    void adoptStructure() noexcept;
    void enterBeats(helper::VoiceMask beatEntries, helper::VoiceMask restarts) noexcept;
    [[nodiscard]] Values resolve(int v,
                                 const groover::ScampBar& entered,
                                 bool bypassAll) const noexcept;
    void loadGroupings(const json_t* data);
    void resetSwitches();
    void forgetEdges() noexcept;
    void measurePeriods(helper::VoiceMask edges) noexcept;
    void composeQueued() noexcept;
    void fit(int v) noexcept;
    void seek(int v) noexcept;
    void playDue() noexcept;
    template <bool kChokes>
    void playVoices() noexcept;
    template <bool kChokes>
    [[nodiscard]] bool play(int voice) noexcept;
    [[nodiscard]] static float position(const Voice& voice, std::int64_t elapsed) noexcept;
    [[nodiscard]] static std::int64_t reach(const Voice& voice, float x) noexcept;
    template <bool kChokes>
    void startSlot(int v, Voice& voice, int slot) noexcept;
    struct Ring {
        float velocity = 0.0F;
        float duration = 0.0F;
    };
    Ring sound(int v, Voice& voice, int slot) noexcept;
    [[nodiscard]] helper::VoiceMask choke(helper::VoiceMask high) noexcept;
    void fade() noexcept;

    static constexpr int kComposeBudget = 4;
    static constexpr std::int64_t kNever = std::numeric_limits<std::int64_t>::max();
    static constexpr std::int64_t kFading = -1;

    GrooverObservation observation_{*this};
    groover::Scratch scratch_;
    std::array<Voice, kMaxVoices> voices_;
    static constexpr int kDefaultMulti = (1 << static_cast<int>(PatternView::Timeline)) |
                                         (1 << static_cast<int>(PatternView::Score)) |
                                         (1 << static_cast<int>(PatternView::Polygon));
    std::bitset<kPatternViews> multiViews_{kDefaultMulti};
    std::array<bool, kDisplayFeatures.size()> displayShown_ = [] {
        std::array<bool, kDisplayFeatures.size()> shown{};
        for (const DisplayFeatureName& name : kDisplayFeatures) {
            shown[static_cast<std::size_t>(name.feature)] = shownByDefault(name.feature);
        }
        return shown;
    }();
    std::array<helper::Latest<groover::Params>, kMaxVoices> adopted_;
    std::array<groover::Grouping, kMaxVoices> groupings_;
    struct GroupingPreview {
        int layer;
        groover::Grouping value;
    };
    std::optional<GroupingPreview> preview_;
    void publishGroupings();
    helper::Latest<std::array<groover::ScampBar, kMaxVoices>> groupingIntent_;
    helper::VoiceMask pending_;
    helper::VoiceMask gates_;
    helper::VoiceMask pendingResets_;
    helper::VoiceMask silencedVoices_;
    helper::VoiceMask struck_;
    helper::VoiceMask fading_;
    int voiceCount_ = 0;
    std::int64_t now_ = 0;
    std::int64_t due_ = 0;
    std::int64_t voicesDue_ = 0;
    std::array<int, kMaxVoices> struckSlots_{};
    std::array<Ring, kMaxVoices> rings_{};
    float fadeStep_ = 0.0F;
    std::unique_ptr<groover::DisplayFrame> frame_;
};

extern rack::Model* modelGroover;

extern template class Main<Groover>;
