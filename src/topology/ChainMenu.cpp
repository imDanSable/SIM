#include "ChainMenu.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "../plugin.hpp"
#include "ChainDefaults.hpp"
#include "Connectable.hpp"

namespace {
rack::plugin::Model* modelFor(NodeIdentity identity)
{
    switch (identity) {
        case NodeIdentity::ReX: return modelReX;
        case NodeIdentity::InX: return modelInX;
        case NodeIdentity::ModX: return modelModX;
        case NodeIdentity::OutX: return modelOutX;
        case NodeIdentity::GaitX: return modelGaitX;
        case NodeIdentity::Phi: return modelPhi;
        case NodeIdentity::Arr: return modelArr;
        case NodeIdentity::Spike: return modelSpike;
        case NodeIdentity::Via: return modelVia;
        case NodeIdentity::Bank: return modelBank;
        case NodeIdentity::Groover: return modelGroover;
        case NodeIdentity::SubX: return modelSubX;
        case NodeIdentity::GrooverChoke: return modelGrooverChoke;
        case NodeIdentity::Mft: return modelMft;
        case NodeIdentity::MftBank:
        case NodeIdentity::MftPoly:
        case NodeIdentity::GrooverChannel: break;
    }
    return nullptr;
}

std::vector<ChainMemberCount> countsFor(const Connectable::UiTopology& topology, ChainSide side)
{
    std::vector<ChainMemberCount> counts;
    for (const auto& member : topology.members[static_cast<std::size_t>(side)]) {
        counts.push_back(ChainMemberCount{member.identity, 1});
    }
    return counts;
}

struct AvailableChoice {
    NodeIdentity identity;
    rack::plugin::Model* model = nullptr;
    ChainSide side = ChainSide::Left;
};

std::vector<AvailableChoice> availableChoices(const Connectable::UiTopology& topology)
{
    const auto choices =
        chainMenuChoices(topology.identity, topology.isMain, countsFor(topology, ChainSide::Left),
                         countsFor(topology, ChainSide::Right));
    std::vector<AvailableChoice> result;
    for (const auto& choice : choices) {
        if (!choice.enabled) { continue; }
        auto* model = modelFor(choice.identity);
        if (!model) { continue; }
        result.push_back(AvailableChoice{choice.identity, model, choice.side});
    }
    return result;
}

bool hasSpaceAt(rack::app::RackWidget& rack,
                const rack::math::Vec& position,
                const rack::math::Vec& size)
{
    const rack::math::Rect target(position, size);
    for (const auto* widget : rack.getModules()) {
        if (target.intersects(widget->box)) { return false; }
    }
    return true;
}

rack::app::ModuleWidget* insertChainModule(rack::app::ModuleWidget& mainModuleWidget,
                                           ChainSide side,
                                           NodeIdentity identity,
                                           rack::app::ModuleWidget* batchAnchor)
{
    if (!APP || !APP->engine || !APP->scene || !APP->scene->rack) { return nullptr; }
    auto* mainModule = dynamic_cast<Connectable*>(mainModuleWidget.module);
    if (!mainModule) { return nullptr; }
    const auto topology = mainModule->uiTopology();
    const auto choices = availableChoices(topology);
    if (std::none_of(choices.begin(), choices.end(), [&](const auto& choice) {
            return choice.side == side && choice.identity == identity;
        })) {
        return nullptr;
    }

    auto* model = modelFor(identity);
    auto* rack = APP->scene->rack;
    rack::app::ModuleWidget* publishedFarthest = nullptr;
    rack::app::ModuleWidget* mainWidget = &mainModuleWidget;
    if (batchAnchor == nullptr) {
        const auto& members = topology.members[static_cast<std::size_t>(side)];
        if (members.empty()) { mainWidget = rack->getModule(mainModule->id); }
        else {
            publishedFarthest = rack->getModule(members.back().moduleId);
            if (publishedFarthest == nullptr) { return nullptr; }
        }
    }
    auto* anchorWidget = chainInsertionAnchor(mainWidget, publishedFarthest, batchAnchor);
    if (!model || !anchorWidget) { return nullptr; }

    auto* newModule = model->createModule();
    if (!newModule) { return nullptr; }
    if (auto* connectable = dynamic_cast<Connectable*>(newModule)) {
        connectable->suppressDefaultChainInsertion();
    }
    APP->engine->addModule(newModule);
    auto* newWidget = model->createModuleWidget(newModule);
    if (!newWidget) {
        APP->engine->removeModule(newModule);
        delete newModule;
        return nullptr;
    }
    newWidget->loadTemplate();

    auto position = anchorWidget->box.pos;
    if (side == ChainSide::Left) {
        const auto gapPosition = position.minus({newWidget->box.size.x, 0.0F});
        position = hasSpaceAt(*rack, gapPosition, newWidget->box.size) ? gapPosition : position;
    }
    else {
        position.x += anchorWidget->box.size.x;
    }
    rack->setModulePosForce(newWidget, position);
    rack->addModule(newWidget);

    if (model->plugin) {
        if (auto* info = rack::settings::getModuleInfo(model->plugin->slug, model->slug)) {
            ++info->added;
            info->lastAdded = rack::system::getUnixTime();
        }
    }
    return newWidget;
}

void pushInsertionHistory(std::string name, std::span<rack::app::ModuleWidget* const> additions)
{
    auto* history = new rack::history::ComplexAction;
    history->name = std::move(name);
    auto* moves = APP->scene->rack->getModuleDragAction();
    if (moves->isEmpty()) { delete moves; }
    else {
        history->push(moves);
    }
    for (auto* widget : additions) {
        auto* addition = new rack::history::ModuleAdd;
        addition->setModule(widget);
        history->push(addition);
    }
    if (history->isEmpty()) { delete history; }
    else {
        APP->history->push(history);
    }
}

void addChainModule(rack::app::ModuleWidget& mainModuleWidget,
                    ChainSide side,
                    NodeIdentity identity)
{
    if (!APP || !APP->history || !APP->scene || !APP->scene->rack) { return; }
    APP->scene->rack->updateModuleOldPositions();
    auto* addition = insertChainModule(mainModuleWidget, side, identity, nullptr);
    if (addition) {
        const std::array additions{addition};
        pushInsertionHistory("add chain module", additions);
    }
}

void addDefaultChain(rack::app::ModuleWidget& mainModuleWidget, const ChainDefault& value)
{
    auto* rack = APP->scene->rack;
    rack->updateModuleOldPositions();
    std::vector<rack::app::ModuleWidget*> additions;
    additions.reserve(value.left.size() + value.right.size());
    auto* leftAnchor = &mainModuleWidget;
    for (const auto identity : value.left) {
        if (auto* addition =
                insertChainModule(mainModuleWidget, ChainSide::Left, identity, leftAnchor)) {
            additions.push_back(addition);
            leftAnchor = addition;
        }
    }
    auto* rightAnchor = &mainModuleWidget;
    for (const auto identity : value.right) {
        if (auto* addition =
                insertChainModule(mainModuleWidget, ChainSide::Right, identity, rightAnchor)) {
            additions.push_back(addition);
            rightAnchor = addition;
        }
    }
    pushInsertionHistory("add default chain", additions);
}

}  // namespace

bool openChainAddMenu(rack::app::ModuleWidget* widget, ChainSide side)
{
    auto* module = widget ? dynamic_cast<Connectable*>(widget->module) : nullptr;
    if (!module || !APP || !APP->scene) { return false; }
    auto available = availableChoices(module->uiTopology());
    std::erase_if(available, [side](const auto& choice) { return choice.side != side; });
    if (available.empty()) { return false; }
    auto* menu = rack::createMenu();
    for (const auto& choice : available) {
        std::string label = choice.model->name;
        if (label.ends_with('X')) { label.replace(label.size() - 1, 1, "ˣ"); }
        menu->addChild(rack::createMenuItem(label, "", [source = rack::WeakPtr(widget), choice]() {
            if (auto* current = source.get()) {
                addChainModule(*current, choice.side, choice.identity);
            }
        }));
    }
    return true;
}

void serviceDefaultChainInsertion(rack::app::ModuleWidget* widget)
{
    if (!widget) { return; }

    auto* module = dynamic_cast<Connectable*>(widget->module);
    if (!module || !module->takeDefaultChainInsertionRequest()) { return; }
    if (!APP || !APP->history || !APP->scene || !APP->scene->rack || APP->history->canRedo()) {
        return;
    }

    const auto topology = module->uiTopology();
    if (!topology.isMain || topology.connected[0] || topology.connected[1]) { return; }
    const auto& stored = chainDefault(topology.identity);
    if (stored.left.empty() && stored.right.empty()) { return; }
    addDefaultChain(*widget, stored);
}

void appendChainContextMenu(rack::ui::Menu* menu, Connectable* module)
{
    if (!menu || !module) { return; }
    const auto topology = module->uiTopology();
    if (!offersSetChainAsDefault(topology.identity, topology.isMain)) { return; }

    const auto moduleId = module->id;
    const auto bindingIdentity = module->bindingIdentity;
    menu->addChild(new rack::ui::MenuSeparator);
    menu->addChild(rack::createMenuItem("Set chain as default", "", [moduleId, bindingIdentity]() {
        if (!APP || !APP->scene || !APP->scene->rack) { return; }
        auto* widget = APP->scene->rack->getModule(moduleId);
        auto* source = widget ? dynamic_cast<Connectable*>(widget->module) : nullptr;
        if (!source || source->bindingIdentity != bindingIdentity) { return; }
        const auto current = source->uiTopology();
        if (!current.isMain) { return; }

        ChainDefault value;
        for (const auto& member : current.members[0]) {
            value.left.push_back(member.identity);
        }
        for (const auto& member : current.members[1]) {
            value.right.push_back(member.identity);
        }
        setChainDefault(current.identity, std::move(value));
        source->storePanelDefault();
    }));
}
