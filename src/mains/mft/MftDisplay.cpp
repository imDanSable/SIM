#include "DisplayReading.hpp"
#include "MftPanel.hpp"

#include <algorithm>
#include <cmath>

namespace {

json_t* displayText(const std::string& text)
{
    auto* value = json_stringn(text.data(), text.size());
    return value ? value : json_string("�");
}

void addBar(json_t* cell, const char* key, float scaled, bool detent)
{
    if (!std::isfinite(scaled)) return;
    float value = std::clamp(scaled, 0.F, 1.F);
    if (detent) {
        const int cc = std::lround(value * 127.F);
        value = mft::detentOffset(cc) / 63.F;
        json_object_set_new(cell, "detent", json_true());
    }
    json_object_set_new(cell, key, json_real(value));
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

std::string Mft::displayFrame() const
{
    const auto active = status(-1);
    const auto& report = reports_.value();
    auto* frame = json_object();
    if (display.light) json_object_set_new(frame, "light", json_true());
    if (display.topBar) json_object_set_new(frame, "topBar", json_true());
    if (display.caps) json_object_set_new(frame, "caps", json_true());
    const bool secondary = display.showSecondary();
    if (!secondary || !display.secondaryGlyphs)
        json_object_set_new(frame, "hideGlyphs", json_true());
    if (active.bank < 0)
        json_object_set_new(frame, "status", json_string(statusText(active.state)));
    else {
        json_object_set_new(frame, "bank", json_integer(active.bank + 1));
        json_object_set_new(frame, "lengths", display.lengthsJson());
        auto* cells = json_array();
        json_object_set_new(frame, "cells", cells);
        for (int position = 0; position < kPositions; ++position) {
            auto* cell = json_object();
            json_array_append_new(cells, cell);
            const auto& face = report.faces[position];
            for (auto gesture : mft::kGestures) {
                const bool turn = gesture == Gesture::Turn;
                if (!turn && !secondary) break;
                const int index = slotIndex(position, gesture);
                const auto& slot = slots_[active.bank][index];
                const auto* key = kGestureLabels[static_cast<int>(gesture)];
                auto* quantity = slot.assignment.target();
                const bool mapped = quantity && quantity->module->model;
                if (!mapped && !slot.conflict) continue;
                if (!turn && display.secondaryGlyphs) {
                    constexpr std::array kGlyphs{"shift", "shiftLock", "latched", "momentary",
                                                 "unknownPress"};
                    const auto glyph = mft::glyph(gesture, face);
                    json_object_set_new(cell,
                                        gesture == Gesture::Press ? "pressGlyph" : "shiftGlyph",
                                        json_string(kGlyphs[static_cast<size_t>(glyph)]));
                }
                if (!mapped) {
                    json_object_set_new(
                        cell, key, json_pack("[s,s,s,s,s]", "", "", "", "", "Restore conflict"));
                    continue;
                }
                if (display.knobColor && !json_object_get(cell, "color"))
                    json_object_set_new(cell, "color", json_integer(face.knobColor));
                std::string value;
                std::string unit;
                const bool showValue = turn || display.secondaryValues;
                const auto rotation =
                    gesture == Gesture::Press ? Display::Rotation::Numbers : display.rotation;
                if (showValue && rotation != Display::Rotation::Numbers)
                    addBar(cell, turn ? "turnBar" : "shiftBar", quantity->getScaledValue(),
                           face.hasDetent);
                if (showValue && rotation != Display::Rotation::Bars) {
                    value = quantity->getDisplayValueString();
                    if (!dynamic_cast<rack::engine::SwitchQuantity*>(quantity))
                        value = mft::displayReading(std::move(value), display.decimals);
                    if (display.units) unit = quantity->getUnit();
                }
                auto* mapping = json_array();
                const bool showLabel = turn || display.secondaryLabels;
                const auto* model = quantity->module->model;
                json_array_append_new(
                    mapping, !showLabel || display.labels == Display::Labels::Parameter
                                 ? json_string("")
                                 : displayText(model->name.empty() ? model->slug : model->name));
                json_array_append_new(mapping,
                                      !showLabel || display.labels == Display::Labels::Module
                                          ? json_string("")
                                          : displayText(quantity->getLabel()));
                json_array_append_new(mapping, displayText(value));
                json_array_append_new(mapping, displayText(unit));
                const auto state = report.routes[index].state;
                if (slot.conflict)
                    json_array_append_new(mapping, json_string("Restore conflict"));
                else if (!playable(state) || state == State::ToggleInputOnly)
                    json_array_append_new(mapping, json_string(statusText(state)));
                json_object_set_new(cell, key, mapping);
            }
        }
    }
    char* data = json_dumps(frame, JSON_COMPACT);
    json_decref(frame);
    std::string result(data);
    free(data);
    return result;
}
