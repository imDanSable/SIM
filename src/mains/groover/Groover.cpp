#include "Groover.hpp"
#include "GrooverFrame.hpp"

#include "Tooltips.hpp"

#include <algorithm>
#include <string>
#include <tuple>

namespace {

int savedInt(const json_t* root, const char* key, int low, int high, int fallback)
{
    const json_t* value = json_object_get(root, key);
    return json_is_integer(value)
               ? static_cast<int>(std::clamp<json_int_t>(json_integer_value(value), low, high))
               : fallback;
}

bool savedBool(const json_t* root, const char* key, bool fallback)
{
    const json_t* value = json_object_get(root, key);
    return json_is_boolean(value) ? json_is_true(value) : fallback;
}

struct LiveQuantity : HelpfulDescription<rack::engine::ParamQuantity> {
    std::string getString() override
    {
        const std::string count =
            static_cast<Groover*>(module)->frame().liveCount(paramId, hideHints);
        if (count.empty()) { return ParamQuantity::getString(); }
        if (hideHints && paramId % Groover::PARAMS_LEN != Groover::PARAM_SWING) {
            return getLabel() + ": " + count;
        }
        return ParamQuantity::getString() + " (" + count + ")";
    }
};

}  // namespace

Groover::Groover() : Main<Groover>(kNodeIdentity), frame_(std::make_unique<groover::DisplayFrame>())
{
    config(PARAMS_TOTAL, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    for (int v = 0; v < kMaxVoices; ++v) {
        adopted_[static_cast<std::size_t>(v)].publish(kUnmade);
    }
    refusedAt_.fill(-1.0);
    noteStructureChange();
    for (int layer = 0; layer < kMaxVoices; ++layer) {
        auto* select = configSwitch<HelpfulDescription<rack::engine::SwitchQuantity>>(
            PARAM_SELECT + layer, 0.0F, 1.0F, layer == pickedLayer ? 1.0F : 0.0F,
            "Select channel " + std::to_string(layer + 1), {"Off", "On"});
        select->description = "Show this channel's settings";
        select->snapEnabled = false;
        select->resetEnabled = false;
        select->randomizeEnabled = false;
        const int at = layer * PARAMS_LEN;
        auto* density = configParam<LiveQuantity>(at + PARAM_DENSITY, 0.0F, 1.0F, 1.0F, "Density",
                                                  "%", 0.0F, 100.0F);
        density->description =
            "Share of slots that play\n"
            "At Ceiling 100%, lowering Density silences more slots, from the lowest rank up";
        configParam<LiveQuantity>(at + PARAM_CEILING, 0.0F, 1.0F, 1.0F, "Ceiling", "%", 0.0F,
                                  100.0F)
            ->description =
            "Lowering slides the playing slots down the ranking\n"
            "100%: the highest ranks play\n"
            "0%: the lowest ranks play\n"
            "At Density 100%, Ceiling has no effect";
        auto* tuplet = configParam<LiveQuantity>(at + PARAM_TUPLET, 0.0F, 1.0F, 0.0F,
                                                 "Tuplet amount", "%", 0.0F, 100.0F);
        tuplet->description = "Share of pulse groups that get tuplets";
        auto* tupletCount =
            configParam<LiveQuantity>(at + PARAM_TUPLET_COUNT, 2.0F, 7.0F, 3.0F, "Tuplet count");
        tupletCount->snapEnabled = true;
        tupletCount->description =
            "Slots (pre-ratcheting) per tuplet, filling the pulse group's full span";
        auto* ratchet = configParam<LiveQuantity>(at + PARAM_RATCHET, 0.0F, 1.0F, 0.0F,
                                                  "Ratchet amount", "%", 0.0F, 100.0F);
        ratchet->description = "Share of eligible slots (pre-ratcheting) that split into hits";
        auto* ratchetCount =
            configParam<LiveQuantity>(at + PARAM_RATCHET_COUNT, 2.0F, 4.0F, 2.0F, "Ratchet count");
        ratchetCount->snapEnabled = true;
        ratchetCount->description = "Hits per ratcheted slot";
        configSwitch<HelpfulDescription<rack::engine::SwitchQuantity>>(
            at + PARAM_RATCHET_HIGHEST, 0.0F, 1.0F, 0.0F, "Ratchet priority",
            {"Lowest-ranked slot", "Highest-ranked slot"})
            ->description = "Which eligible slots split first";
        configSwitch<HelpfulDescription<rack::engine::SwitchQuantity>>(
            at + PARAM_TUPLET_SLOTS, 0.0F, 2.0F, 0.0F, "Tuplet slots",
            {"Excluded", "Included", "Preferred"})
            ->description = "Whether slots in tuplets may ratchet, or ratchet first";
        configSwitch<HelpfulDescription<rack::engine::SwitchQuantity>>(
            at + PARAM_THINNING_POSITION, 0.0F, 2.0F, 2.0F, "Thinning position",
            {"Before tuplets", "After tuplets", "After ratchets"})
            ->description =
            "Where THINNING turns slots into rests: before tuplets, after tuplets or after "
            "ratchets";
        for (const auto& [id, stage, on] : {std::tuple{PARAM_RANK_TUPLET, "Tuplet", true},
                                            {PARAM_RANK_RATCHET, "Ratchet", true},
                                            {PARAM_RANK_DENSITY, "Density", true},
                                            {PARAM_RANK_VELOCITY, "Velocity", false},
                                            {PARAM_RANK_DURATION, "Duration", false}}) {
            configSwitch(at + id, 0.0F, 1.0F, on ? 1.0F : 0.0F, std::string("Randomize ") + stage,
                         {"Off", "On"});
        }
        configParam<LiveQuantity>(at + PARAM_VELOCITY_DEPTH, -1.0F, 1.0F, 0.4F,
                                  "Velocity variation", "%", 0.0F, 100.0F)
            ->description =
            "Moves each slot's velocity from Base velocity toward 0–10 V by rank\n"
            "At 100% the highest rank is 10 V and the lowest 0 V\n"
            "Negative values reverse the ranks";
        configSwitch<HelpfulDescription<rack::engine::SwitchQuantity>>(
            at + PARAM_VARIATION_RANGE, 0.0F, 1.0F, 1.0F, "Variation range",
            {"All slots", "Playing slots"})
            ->description =
            "Which slots both variation knobs spread their ranks over: all slots, or only the "
            "slots that play";
        configParam<LiveQuantity>(at + PARAM_BASE_VELOCITY, 0.0F, 10.0F, 10.0F, "Base velocity",
                                  " V")
            ->description = "Velocity of every slot at Velocity variation 0%";
        auto* skip = configParam<LiveQuantity>(at + PARAM_SKIP, -1.0F, 1.0F, 0.0F, "Skip", "%",
                                               0.0F, 100.0F);
        skip->description =
            "Randomly skips selected slots, favoring lower ranks\nNegative values favor skipping "
            "higher ranks";
        configParam<LiveQuantity>(at + PARAM_SWING, -1.0F, 1.0F, 0.0F, "Swing", "%", 0.0F, 100.0F)
            ->description =
            "The percentage shows the knob setting. Timing includes Swing CV\n"
            "Zero swing after CV plays straight. Negative swing reverses the shift";
        configSwitch<HelpfulDescription<rack::engine::SwitchQuantity>>(
            PARAM_SWING_MODE + layer, static_cast<float>(groover::SwingMode::Beat),
            static_cast<float>(groover::SwingMode::Rank),
            static_cast<float>(groover::SwingMode::HalfBeat), "Swing mode",
            {"Pairs of beats", "Pairs of half beats", "Pairs of quarter beats", "Group first",
             "Group inside", "Rank"})
            ->description =
            "1 beat pairs clock beats within each bar and playback loop\n"
            "1/2 beat swings eighths and 1/4 beat swings sixteenths on a quarter-note clock\n"
            "First stretches the first slot of each pulse group, Inside the inner slots\n"
            "With two slots, Inside works like First. A single slot stays put\n"
            "Rank moves lower ranks farther";
        auto* bypass = configSwitch<HelpfulDescription<rack::engine::SwitchQuantity>>(
            PARAM_SWING_BYPASS + layer, 0.0F, 1.0F, 0.0F, "Bypass swing", {"Off", "On"});
        bypass->randomizeEnabled = false;
        bypass->description =
            "Play straight on this channel, keeping the Swing knob, CV and mode settings\n"
            "Follows Sync update";
        configParam<HelpfulDescription<rack::engine::ParamQuantity>>(
            at + PARAM_DURATION, 0.0F, 1.0F, 0.8F, "Gate duration", "%", 0.0F, 100.0F)
            ->description =
            "Each gate's duration as a share of its slot\n"
            "Every gate lasts 1–99% of its slot, after variation";
        configParam<LiveQuantity>(at + PARAM_DURATION_SPREAD, -1.0F, 1.0F, 0.4F,
                                  "Gate duration variation", "%", 0.0F, 100.0F)
            ->description =
            "Shortens gates of lower-ranked slots\n"
            "Negative values shorten gates of higher-ranked slots";
        auto* groupingMode = configSwitch<HelpfulDescription<rack::engine::SwitchQuantity>>(
            PARAM_GROUPING_MODE + layer, 0.0F, 1.0F, 0.0F, "Grouping mode", {"Barlow", "SCAMP"});
        groupingMode->randomizeEnabled = false;
        groupingMode->description =
            "Barlow derives the metric hierarchy from the meter\n"
            "SCAMP lets you define your own grouping";
        auto* beats = configParam<HelpfulDescription<rack::engine::ParamQuantity>>(
            at + PARAM_BEATS, 1.0F, 16.0F, 4.0F, "Beats per bar");
        beats->snapEnabled = true;
        beats->description = "Each clock trigger advances one beat";
        auto* bars = configParam<HelpfulDescription<rack::engine::ParamQuantity>>(
            at + PARAM_BARS, 1.0F, 4.0F, 1.0F, "Bars per pattern");
        bars->snapEnabled = true;
        bars->description = "Bars the pattern spans before it repeats";
        auto* rate = configParam<LiveQuantity>(at + PARAM_RATE, 1.0F, 4.0F, 1.0F, "Rate");
        rate->snapEnabled = true;
        rate->description =
            "Pulses per beat\n2 and 4 split each beat in two or four; 3 splits it in three, as in "
            "compound time";
        configParam<LiveQuantity>(at + PARAM_START, 0.0F, 1.0F, 0.0F, "Playback start", "%", 0.0F,
                                  100.0F)
            ->description = "Moves the loop's first beat later by this share of the pattern";
        configParam<LiveQuantity>(at + PARAM_LENGTH, 0.0F, 1.0F, 1.0F, "Playback length", "%", 0.0F,
                                  100.0F)
            ->description = "Share of the pattern the loop plays, in whole beats";
        for (const auto& [id, name, moves] :
             {std::tuple{PARAM_DENSITY_ROTATION, "Density rotation", "which slots play"},
              {PARAM_TUPLET_ROTATION, "Tuplet rotation", "which pulse groups get tuplets"},
              {PARAM_RATCHET_ROTATION, "Ratchet rotation", "which eligible slots ratchet"},
              {PARAM_VELOCITY_ROTATION, "Velocity rotation", "which slots get which velocity"}}) {
            configParam<HelpfulDescription<rack::engine::ParamQuantity>>(at + id, 0.0F, 1.0F, 0.0F,
                                                                         name, "%", 0.0F, 100.0F)
                ->description =
                std::string("Shifts its ranking later in time by this share\nMoves ") + moves;
        }
        configParam<LiveQuantity>(at + PARAM_RANDOM_RANK, 0.0F, 1.0F, 0.0F, "Randomize", "%", 0.0F,
                                  100.0F)
            ->description = "Randomly reorders slot ranks, up to the whole list";
    }
    for (const auto& [first, name, description] :
         {std::tuple{PARAM_SOLO, " solo",
                     "While any channel is soloed, only soloed channels play, muted or not\n"
                     "Shift-click clears every solo"},
          {PARAM_MUTE, " mute", "Silences the channel\nShift-click clears every mute"}}) {
        for (int channel = 0; channel < kMaxVoices; ++channel) {
            auto* quantity = configSwitch<HelpfulDescription<rack::engine::SwitchQuantity>>(
                first + channel, 0.0F, 1.0F, 0.0F, channelLabel(channel, "") + name, {"Off", "On"});
            quantity->description = description;
            quantity->randomizeEnabled = false;
        }
    }
    auto* bypassAll = configSwitch<HelpfulDescription<rack::engine::SwitchQuantity>>(
        PARAM_SWING_BYPASS_ALL, 0.0F, 1.0F, 0.0F, "Bypass all swing", {"Off", "On"});
    bypassAll->randomizeEnabled = false;
    bypassAll->description =
        "Play all channels straight at their next Sync update\n"
        "Turn off to hear each channel's own Swing and Bypass settings";
    configInput<HelpfulPortInfo>(INPUT_CLOCK, "Clock")->description =
        "Advances one beat on each rising edge";
    configInput<HelpfulPortInfo>(INPUT_RESET, "Reset")->description =
        "Restarts the loop from its first beat on a rising edge";
    for (const auto& [id, name] : {std::pair{INPUT_DENSITY_CV, "Density CV"},
                                   {INPUT_CEILING_CV, "Ceiling CV"},
                                   {INPUT_TUPLET_CV, "Tuplet amount CV"},
                                   {INPUT_RATCHET_CV, "Ratchet amount CV"},
                                   {INPUT_SKIP_CV, "Skip CV"},
                                   {INPUT_SWING_CV, "Swing CV"},
                                   {INPUT_VELOCITY_DEPTH_CV, "Velocity variation CV"},
                                   {INPUT_BASE_VELOCITY_CV, "Base velocity CV"},
                                   {INPUT_DURATION_CV, "Gate duration CV"},
                                   {INPUT_DURATION_SPREAD_CV, "Gate duration variation CV"},
                                   {INPUT_START_CV, "Playback start CV"},
                                   {INPUT_LENGTH_CV, "Playback length CV"},
                                   {INPUT_DENSITY_ROTATION_CV, "Density rotation CV"},
                                   {INPUT_TUPLET_ROTATION_CV, "Tuplet rotation CV"},
                                   {INPUT_RATCHET_ROTATION_CV, "Ratchet rotation CV"},
                                   {INPUT_VELOCITY_ROTATION_CV, "Velocity rotation CV"},
                                   {INPUT_RANDOM_RANK_CV, "Randomize CV"}}) {
        configInput<HelpfulPortInfo>(id, name)->description =
            "Adds to the knob: 10 V moves it across its whole range";
    }
    configOutput<HelpfulPortInfo>(OUTPUT_GATE, "Gate")->description = "10 V while a gate is open";
    configOutput<HelpfulPortInfo>(OUTPUT_VELOCITY, "Velocity")->description =
        "Velocity of the playing gate, 0–10 V\nHeld until the next gate opens";
    configOutput<HelpfulPortInfo>(OUTPUT_EOC, "End of cycle")->description =
        "10 V for one beat each time the whole pattern completes\n"
        "Playback start and length do not move it";
    configOutput<HelpfulPortInfo>(OUTPUT_EOB, "End of bar")->description =
        "10 V for one beat each time a bar completes";
    configOutput<HelpfulPortInfo>(OUTPUT_DURATION, "Duration")->description =
        "Gate duration as CV\n10 V for the longest slot the meter allows";
}

Groover::LayerValues Groover::layerValues(int layer)
{
    LayerValues values{};
    for (int control = 0; control < kLayerControls; ++control) {
        values.params[static_cast<std::size_t>(control)] =
            params[layerParam(layer, control)].getValue();
    }
    values.grouping = grouping(layer);
    return values;
}

Groover::LayerValues Groover::defaultValues() noexcept
{
    LayerValues values{};
    for (int control = 0; control < kLayerControls; ++control) {
        values.params[static_cast<std::size_t>(control)] =
            paramQuantities[layerParam(0, control)]->getDefaultValue();
    }
    return values;
}

void Groover::setLayers(helper::VoiceMask layers, const LayerValues& values)
{
    Layers batch{};
    for (const int layer : layers) {
        batch[static_cast<std::size_t>(layer)] = values;
    }
    setLayers(layers, batch);
}

void Groover::setLayers(helper::VoiceMask layers, const Layers& values)
{
    for (const int layer : layers) {
        const LayerValues& value = values[static_cast<std::size_t>(layer)];
        for (int control = 0; control < kLayerControls; ++control) {
            params[layerParam(layer, control)].setValue(
                value.params[static_cast<std::size_t>(control)]);
        }
        groupings_[static_cast<std::size_t>(layer)] = value.grouping;
    }
    publishGroupings();
}

void Groover::setGrouping(int layer, const groover::Grouping& grouping)
{
    preview_.reset();
    groupings_[static_cast<std::size_t>(layer)] = grouping;
    publishGroupings();
}

const groover::Grouping& Groover::groupingWithPreview(int layer) const noexcept
{ return preview_ && preview_->layer == layer ? preview_->value : grouping(layer); }

void Groover::previewGrouping(int layer, const groover::Grouping& value)
{
    if (groupingWithPreview(layer) == value) { return; }
    preview_ = GroupingPreview{layer, value};
    publishGroupings();
}

void Groover::cancelGroupingPreview()
{
    if (!preview_) { return; }
    preview_.reset();
    publishGroupings();
}

void Groover::publishGroupings()
{
    std::array<groover::ScampBar, kMaxVoices> bars;
    for (std::size_t i = 0; i < bars.size(); ++i) {
        bars[i] = groupingWithPreview(static_cast<int>(i)).bar;
    }
    groupingIntent_.publish(bars);
}

std::string Groover::channelLabel(int layer, const std::string& name)
{ return name.empty() ? "Channel " + std::to_string(layer + 1) : name; }

std::string Groover::channelShortLabel(int layer, const std::string& name)
{ return name.empty() ? "chan. " + std::to_string(layer + 1) : name; }

std::string Groover::channelHeading(int layer) const
{
    const std::string& name = channelNames[static_cast<std::size_t>(layer)];
    const std::string number = channelLabel(layer, "");
    return name.empty() ? number : number + ": " + name;
}

json_t* Groover::dataToJson()
{
    json_t* root = json_object();
    json_object_set_new(root, "polyphony", json_integer(polyphony));
    json_object_set_new(root, "syncUpdate", json_integer(static_cast<int>(syncUpdate)));
    json_object_set_new(root, "resetMode", json_integer(static_cast<int>(resetMode)));
    json_object_set_new(root, "playSync", json_boolean(playSync));
    json_object_set_new(root, "clockNote", json_integer(static_cast<int>(clockNote)));
    json_object_set_new(root, "rankOperator", json_integer(static_cast<int>(rankOperator)));
    json_object_set_new(root, "rankReroll", json_integer(static_cast<int>(rankReroll)));
    json_object_set_new(root, "displayChannel", json_integer(pickedLayer));
    json_t* names = json_array();
    for (const std::string& name : channelNames) {
        json_array_append_new(names, json_string(name.c_str()));
    }
    json_object_set_new(root, "channelNames", names);
    json_t* groupings = json_array();
    for (const auto& entered : groupings_) {
        json_array_append_new(groupings, json_string(entered.text.c_str()));
    }
    json_object_set_new(root, "groupings", groupings);
    json_t* display = json_object();
    for (const DisplayFeatureName& name : kDisplayFeatures) {
        json_object_set_new(display, name.key, json_boolean(displays(name.feature)));
    }
    json_object_set_new(root, "display", display);
    json_object_set_new(root, "flapOpen", json_boolean(flapOpen));
    json_object_set_new(root, "pickerOpen", json_boolean(pickerOpen));
    json_object_set_new(root, "gridViews", json_integer(multiViews_.to_ulong()));
    json_object_set_new(root, "patternView", json_integer(static_cast<int>(patternView)));
    return root;
}

void Groover::dataFromJson(json_t* root)
{
    loadGroupings(root);
    polyphony = savedInt(root, "polyphony", kFollowClock, kMaxVoices, kFollowClock);
    const json_t* sync = json_object_get(root, "syncUpdate");
    syncUpdate =
        json_is_integer(sync) && json_integer_value(sync) == static_cast<int>(SyncUpdate::Pattern)
            ? SyncUpdate::Pattern
            : SyncUpdate::Beat;
    const json_t* reset = json_object_get(root, "resetMode");
    resetMode = json_is_integer(reset) &&
                        json_integer_value(reset) == static_cast<int>(ResetMode::NextClock)
                    ? ResetMode::NextClock
                    : ResetMode::Instant;
    playSync = json_is_true(json_object_get(root, "playSync"));
    clockNote = static_cast<ClockNote>(
        savedInt(root, "clockNote", 0, 2, static_cast<int>(ClockNote::Quarter)));
    rankOperator = static_cast<groover::RankOperator>(
        savedInt(root, "rankOperator", 0, 5, static_cast<int>(groover::RankOperator::Gaussian)));
    rankReroll = static_cast<RankReroll>(
        savedInt(root, "rankReroll", 0, 2, static_cast<int>(RankReroll::Replay)));
    pickedLayer = savedInt(root, "displayChannel", 0, kMaxVoices - 1, pickedLayer);
    syncLayerButtons();
    flapOpen = savedBool(root, "flapOpen", flapOpen);
    pickerOpen = savedBool(root, "pickerOpen", pickerOpen);
    multiViews_ = savedInt(root, "gridViews", 0, (1 << kPatternViews) - 1, kDefaultMulti);
    patternView = static_cast<PatternView>(savedInt(root, "patternView", 0, kPatternViews - 1,
                                                    static_cast<int>(PatternView::Circular)));
    const json_t* names = json_object_get(root, "channelNames");
    for (std::size_t layer = 0; layer < channelNames.size(); ++layer) {
        const json_t* name = json_array_get(names, layer);
        std::string& kept = channelNames[layer];
        kept = json_is_string(name) ? json_string_value(name) : "";
        kept.resize(rack::string::UTF8CodepointPos(kept, kNameLength));
    }
    const json_t* display = json_object_get(root, "display");
    for (const DisplayFeatureName& name : kDisplayFeatures) {
        setDisplays(name.feature, savedBool(display, name.key, shownByDefault(name.feature)));
    }
    noteStructureChange();
}

void Groover::loadGroupings(const json_t* data)
{
    preview_.reset();
    const json_t* saved = json_object_get(data, "groupings");
    for (int layer = 0; layer < kMaxVoices; ++layer) {
        const json_t* text = json_array_get(saved, static_cast<std::size_t>(layer));
        groupings_[static_cast<std::size_t>(layer)] =
            json_is_string(text)
                ? groover::parseGrouping({json_string_value(text), json_string_length(text)})
                      .value_or(groover::Grouping{})
                : groover::Grouping{};
    }
    publishGroupings();
}

void Groover::resetSwitches()
{
    params[PARAM_SWING_BYPASS_ALL].setValue(0.0F);
    for (int layer = 0; layer < kMaxVoices; ++layer) {
        params[PARAM_SWING_MODE + layer].setValue(static_cast<float>(groover::SwingMode::Rank));
        params[PARAM_SWING_BYPASS + layer].setValue(0.0F);
        params[PARAM_GROUPING_MODE + layer].setValue(0.0F);
    }
}

void Groover::paramsFromJson(json_t* root)
{
    resetSwitches();
    Connectable::paramsFromJson(root);
    if (json_array_size(root) == PARAM_SWING_BYPASS) {
        for (int layer = 0; layer < kMaxVoices; ++layer) {
            auto& mode = params[PARAM_SWING_MODE + layer];
            mode.setValue(static_cast<float>(legacySwingMode(static_cast<int>(mode.getValue()))));
        }
    }
}

void Groover::fromJson(json_t* root)
{
    Connectable::fromJson(root);
    if (json_object_get(root, "params") == nullptr) { resetSwitches(); }
    const auto* data = json_object_get(root, "data");
    if (data == nullptr) { loadGroupings(nullptr); }
    const int legacy = savedInt(data, "firmware", 0, 1, -1);
    if (legacy >= 0) {
        for (int layer = 0; layer < kMaxVoices; ++layer) {
            params[PARAM_GROUPING_MODE + layer].setValue(static_cast<float>(legacy));
        }
    }
}

void Groover::onReset(const ResetEvent& event)
{
    Connectable::onReset(event);
    loadGroupings(nullptr);
}
