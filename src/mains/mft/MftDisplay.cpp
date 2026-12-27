#include "Mft.hpp"

#include "DisplayReading.hpp"
#include "MftOsdLayout.hpp"
#include "MftPanel.hpp"

#include <algorithm>
#include <cmath>

namespace {

json_t* displayText(const std::string& text)
{
    auto* value = json_stringn(text.data(), text.size());
    return value ? value : json_string("�");
}

json_t* cellJson(const mft::Cell& cell)
{
    constexpr std::array kGlyphs{"shift", "shiftLock", "latched", "momentary", "unknownPress"};
    auto* result = json_object();
    if (cell.color) json_object_set_new(result, "color", json_integer(*cell.color));
    for (auto gesture : mft::kGestures) {
        const auto& reading = cell[gesture];
        if (!reading) continue;
        if (reading->glyph)
            json_object_set_new(result,
                                gesture == Mft::Gesture::Press ? "pressGlyph" : "shiftGlyph",
                                json_string(kGlyphs[static_cast<size_t>(*reading->glyph)]));
        if (reading->bar) {
            if (cell.detent) json_object_set_new(result, "detent", json_true());
            json_object_set_new(result, gesture == Mft::Gesture::Turn ? "turnBar" : "shiftBar",
                                json_real(*reading->bar));
        }
        auto* mapping = json_array();
        for (const auto* text :
             {&reading->module, &reading->label, &reading->value, &reading->unit})
            json_array_append_new(mapping, displayText(*text));
        if (reading->warning) json_array_append_new(mapping, json_string(reading->warning));
        json_object_set_new(result, Mft::kGestureLabels[static_cast<int>(gesture)], mapping);
    }
    return result;
}

std::optional<float> barOf(float scaled, bool detent)
{
    if (!std::isfinite(scaled)) return std::nullopt;
    const float value = std::clamp(scaled, 0.F, 1.F);
    return detent ? mft::detentOffset(std::lround(value * 127.F)) / 63.F : value;
}

}  // namespace

const char* Mft::statusText(State state)
{
    switch (state) {
        case State::Idle: return "Select ports";
        case State::Reading: return "Reading Twister...";
        case State::Invalid: return "Invalid read";
        case State::TimedOut: return "Read timed out";
        case State::Changed: return "Changed - clear map";
        case State::SelectingBank: return "Selecting bank...";
        case State::Unsupported: return "Unsupported turn";
        case State::UnsupportedPress: return "Unsupported press";
        case State::Shift: return "Shift switch";
        case State::ToggleInputOnly: return "Toggle - input only";
        case State::Toggle: return "Ready - CC toggle";
        case State::BankSelector: return "Bank selector";
        case State::Ambiguous: return "Ambiguous CC";
        case State::Ready: return "Ready";
    }
    return "";
}

Mft::Display Mft::defaultDisplay;

json_t* Mft::Display::toJson() const
{
    return json_pack("{s:i,s:i,s:b,s:b,s:b,s:b,s:b,s:b,s:b,s:b,s:i,s:o}", "labels",
                     static_cast<int>(labels), "rotation", static_cast<int>(rotation),
                     "secondaryLabels", secondaryLabels, "secondaryGlyphs", secondaryGlyphs,
                     "units", units, "secondaryValues", secondaryValues, "light", light,
                     "knobColor", knobColor, "topBar", topBar, "caps", caps, "decimals", decimals,
                     "lengths", lengthsJson());
}

Mft::Display Mft::Display::fromJson(const json_t* options)
{
    Display display;
    if (options) {
        const auto labels = json_integer_value(json_object_get(options, "labels"));
        if (labels >= 0 && labels <= static_cast<int>(Display::Labels::Parameter))
            display.labels = static_cast<Display::Labels>(labels);
        const auto rotation = json_integer_value(json_object_get(options, "rotation"));
        if (rotation >= 0 && rotation <= static_cast<int>(Rotation::Both))
            display.rotation = static_cast<Rotation>(rotation);
        const bool visible = !json_is_false(json_object_get(options, "secondaryAssignments"));
        display.secondaryLabels =
            visible && !json_is_false(json_object_get(options, "secondaryLabels"));
        display.secondaryValues =
            visible && json_is_true(json_object_get(options, "secondaryValues"));
        display.secondaryGlyphs = !json_is_false(json_object_get(options, "secondaryGlyphs"));
        auto* decimals = json_object_get(options, "decimals");
        const auto digits = json_integer_value(decimals);
        if (json_is_integer(decimals) && digits >= -1 && digits <= Display::kMaxDecimals)
            display.decimals = digits;
        const auto* lengths = json_object_get(options, "lengths");
        for (size_t i = 0; i < display.lengths.size(); ++i) {
            const auto length = json_integer_value(json_array_get(lengths, i));
            if (length > 0 && length <= Display::kMaxLength) display.lengths[i] = length;
        }
        display.units = !json_is_false(json_object_get(options, "units"));
        display.light = json_is_true(json_object_get(options, "light"));
        auto* color = json_object_get(options, "knobColor");
        display.knobColor = json_is_true(color ? color : json_object_get(options, "detent"));
        display.topBar = json_is_true(json_object_get(options, "topBar"));
        display.caps = json_is_true(json_object_get(options, "caps"));
    }
    return display;
}

json_t* Mft::Display::lengthsJson() const
{
    auto* result = json_array();
    for (int length : lengths)
        json_array_append_new(result, json_integer(length));
    return result;
}

json_t* Mft::Osd::toJson() const
{
    return json_pack("{s:i,s:f,s:f,s:f,s:f}", "mode", static_cast<int>(mode), "size", size, "x",
                     place.x, "y", place.y, "timeout", timeout);
}

Mft::Osd Mft::Osd::fromJson(const json_t* options)
{
    Osd osd;
    const auto read = [&](const char* key, float& value, float low, float high) {
        const auto* saved = json_object_get(options, key);
        if (json_is_number(saved))
            value = std::clamp(static_cast<float>(json_number_value(saved)), low, high);
    };
    const auto mode = json_integer_value(json_object_get(options, "mode"));
    if (mode > 0 && mode <= static_cast<int>(Mode::Timed)) osd.mode = static_cast<Mode>(mode);
    read("size", osd.size, mft::OsdLayout::kMinSize, 10.F);
    read("x", osd.place.x, 0.F, 1.F);
    read("y", osd.place.y, 0.F, 1.F);
    const auto timeout = json_number_value(json_object_get(options, "timeout"));
    if (std::find(kTimeouts.begin(), kTimeouts.end(), timeout) != kTimeouts.end())
        osd.timeout = timeout;
    return osd;
}

mft::Cell Mft::displayCell(int position, unsigned revealed) const
{
    const auto& report = reports_.value();
    const auto& face = report.faces[position];
    mft::Cell cell;
    cell.detent = face.hasDetent;
    for (auto gesture : mft::kGestures) {
        const bool turn = gesture == Gesture::Turn;
        const bool reveal = revealed & (1U << static_cast<int>(gesture));
        if (!turn && !display.showSecondary() && !reveal) continue;
        const int index = slotIndex(position, gesture);
        const auto& slot = slots_[report.bank][index];
        auto* quantity = slot.assignment.target();
        const bool mapped = quantity && quantity->module->model;
        if (!mapped && !slot.conflict) continue;
        auto& reading = cell[gesture].emplace();
        if (!turn && display.secondaryGlyphs) reading.glyph = mft::glyph(gesture, face);
        if (slot.conflict) reading.warning = "Restore conflict";
        if (!mapped) continue;

        if (display.knobColor) cell.color = face.knobColor;
        const auto rotation =
            gesture == Gesture::Press ? Display::Rotation::Numbers : display.rotation;
        const bool showValue = turn || display.secondaryValues || reveal;
        if (showValue && rotation != Display::Rotation::Numbers)
            reading.bar = barOf(quantity->getScaledValue(), face.hasDetent);
        if (showValue && rotation != Display::Rotation::Bars) {
            reading.value = quantity->getDisplayValueString();
            if (!dynamic_cast<rack::engine::SwitchQuantity*>(quantity))
                reading.value = mft::displayReading(std::move(reading.value), display.decimals);
            if (display.units) reading.unit = quantity->getUnit();
        }
        if (turn || display.secondaryLabels) {
            const auto* model = quantity->module->model;
            if (display.labels != Display::Labels::Parameter)
                reading.module = model->name.empty() ? model->slug : model->name;
            if (display.labels != Display::Labels::Module) reading.label = quantity->getLabel();
        }
        const auto state = report.routes[index].state;
        if (!slot.conflict && (!playable(state) || state == State::ToggleInputOnly))
            reading.warning = statusText(state);
    }
    return cell;
}

mft::OsdView Mft::osdView(double now, bool held) const
{
    using Mode = Osd::Mode;
    if (osd.mode == Mode::Off) return {};
    const auto active = status(-1);
    mft::OsdView view;
    view.bank = active.bank;
    if (active.bank < 0) {
        if (osd.mode == Mode::Pinned) view.status = statusText(active.state);
        return view;
    }
    std::array<unsigned, kPositions> gestures{};
    for (int position = 0; position < kPositions; ++position)
        gestures[position] = played(position, now);
    const bool any = std::any_of(gestures.begin(), gestures.end(), [](unsigned g) { return g; });
    if (osd.mode == Mode::Timed && !any && !held) return view;
    for (int position = 0; position < kPositions; ++position) {
        const bool row = osd.mode == Mode::Row;
        const auto recent = gestures[position];
        if (row && !recent) continue;
        view.items.push_back({position, recent != 0, displayCell(position, row ? recent : 0)});
    }
    return view;
}

std::string Mft::displayFrame() const
{
    const auto active = status(-1);
    auto* frame = json_object();
    if (display.light) json_object_set_new(frame, "light", json_true());
    if (display.topBar) json_object_set_new(frame, "topBar", json_true());
    if (display.caps) json_object_set_new(frame, "caps", json_true());
    if (!display.showGlyphKey()) json_object_set_new(frame, "hideGlyphs", json_true());
    if (active.bank < 0)
        json_object_set_new(frame, "status", json_string(statusText(active.state)));
    else {
        json_object_set_new(frame, "bank", json_integer(active.bank + 1));
        json_object_set_new(frame, "lengths", display.lengthsJson());
        auto* cells = json_array();
        json_object_set_new(frame, "cells", cells);
        for (int position = 0; position < kPositions; ++position)
            json_array_append_new(cells, cellJson(displayCell(position)));
    }
    char* data = json_dumps(frame, JSON_COMPACT);
    json_decref(frame);
    std::string result(data);
    free(data);
    return result;
}
