#include "GrooverLayerCommands.hpp"

#include "Groover.hpp"

#include <memory>
#include <optional>
#include <vector>

namespace groover {
namespace {

std::optional<Groover::LayerValues> copiedLayer;

struct LayerChange {
    int layer;
    Groover::LayerValues before;
    Groover::LayerValues after;
};

struct LayersAction : rack::history::ModuleAction {
    std::vector<LayerChange> changes;

    void restore(bool undo)
    {
        auto* groover = dynamic_cast<Groover*>(APP->engine->getModule(moduleId));
        if (groover == nullptr) { return; }
        Groover::Layers values{};
        helper::VoiceMask layers;
        for (const LayerChange& change : changes) {
            const auto& target = undo ? change.before : change.after;
            auto current = groover->layerValues(change.layer);
            for (std::size_t control = 0; control < current.params.size(); ++control) {
                if (change.before.params[control] != change.after.params[control]) {
                    current.params[control] = target.params[control];
                }
            }
            if (change.before.grouping != change.after.grouping) {
                current.grouping = target.grouping;
            }
            values[static_cast<std::size_t>(change.layer)] = current;
            layers |= helper::VoiceMask::of(change.layer);
        }
        groover->setLayers(layers, values);
    }

    void undo() override
    { restore(true); }
    void redo() override
    { restore(false); }
};

template <typename Write>
void undoable(Groover* groover, helper::VoiceMask layers, const char* name, Write write)
{
    auto* action = new LayersAction;
    action->moduleId = groover->id;
    action->name = name;
    for (const int layer : layers) {
        action->changes.push_back({layer, groover->layerValues(layer), {}});
    }
    write();
    for (LayerChange& change : action->changes) {
        change.after = groover->layerValues(change.layer);
    }
    std::erase_if(action->changes, [](const LayerChange& c) { return c.before == c.after; });
    if (action->changes.empty()) { delete action; }
    else {
        APP->history->push(action);
    }
}

}  // namespace

void copyLayer(Groover* groover, int layer)
{ copiedLayer = groover->layerValues(layer); }

bool hasCopiedLayer()
{ return copiedLayer.has_value(); }

void pasteLayer(Groover* groover, int layer)
{
    if (!copiedLayer) { return; }
    const auto picked = helper::VoiceMask::of(layer);
    undoable(groover, picked, "paste channel", [&] { groover->setLayers(picked, *copiedLayer); });
}

void copyLayerToAll(Groover* groover, int layer)
{
    const auto others =
        helper::VoiceMask::first(groover->displayVoices()).without(helper::VoiceMask::of(layer));
    undoable(groover, others, "copy channel to all",
             [&] { groover->setLayers(others, groover->layerValues(layer)); });
}

void initializeLayer(Groover* groover, int layer)
{
    const auto picked = helper::VoiceMask::of(layer);
    undoable(groover, picked, "initialize channel",
             [&] { groover->setLayers(picked, groover->defaultValues()); });
}

bool applyGrouping(Groover* groover, int layer, std::string_view text)
{
    const auto grouping = parseGrouping(text);
    if (!grouping) { return false; }
    const auto picked = helper::VoiceMask::of(layer);
    undoable(groover, picked, "change grouping", [&] { groover->setGrouping(layer, *grouping); });
    return true;
}

void clearSwitches(Groover* groover, int first)
{
    auto action = std::make_unique<rack::history::ComplexAction>();
    action->name = first == Groover::PARAM_SOLO ? "clear solos" : "clear mutes";
    for (int id = first; id < first + Groover::kMaxVoices; ++id) {
        auto* quantity = groover->getParamQuantity(id);
        if (quantity->isMin()) { continue; }
        auto* change = new rack::history::ParamChange;
        change->moduleId = groover->id;
        change->paramId = id;
        change->oldValue = quantity->getValue();
        change->newValue = quantity->getMinValue();
        action->push(change);
        quantity->setMin();
    }
    if (!action->isEmpty()) { APP->history->push(action.release()); }
}

}  // namespace groover
