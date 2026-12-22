#include "DisplayReading.hpp"
#include "Mft.hpp"

namespace {

json_t* displayText(const std::string& text)
{
    auto* value = json_stringn(text.data(), text.size());
    return value ? value : json_string("�");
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
            for (auto gesture : {Gesture::Turn, Gesture::Shifted, Gesture::Press}) {
                const int index = slotIndex(position, gesture);
                const auto& slot = slots_[active.bank][index];
                const auto* key = kGestureLabels[static_cast<int>(gesture)];
                auto* quantity = slot.assignment.target();
                if (!quantity || !quantity->module->model) {
                    if (slot.conflict)
                        json_object_set_new(
                            cell, key,
                            json_pack("[s,s,s,s,s]", "", "", "", "", "Restore conflict"));
                    continue;
                }
                if (display.knobColor && !json_object_get(cell, "color"))
                    json_object_set_new(cell, "color",
                                        json_integer(report.faces[position].knobColor));
                std::string value;
                std::string unit;
                if (gesture == Gesture::Turn || display.secondaryValues) {
                    value = quantity->getDisplayValueString();
                    if (!dynamic_cast<rack::engine::SwitchQuantity*>(quantity))
                        value = mft::displayReading(std::move(value), display.decimals);
                    if (display.units) unit = quantity->getUnit();
                }
                auto* mapping = json_array();
                const auto* model = quantity->module->model;
                json_array_append_new(
                    mapping, display.labels == Display::Labels::Parameter
                                 ? json_string("")
                                 : displayText(model->name.empty() ? model->slug : model->name));
                json_array_append_new(mapping, display.labels == Display::Labels::Module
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
