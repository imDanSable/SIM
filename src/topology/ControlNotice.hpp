#pragma once

#include "Node.hpp"

[[nodiscard]] inline rack::app::ModuleWidget* mainWidgetOf(const rack::engine::Module* module)
{
    const auto* node = dynamic_cast<const Node*>(module);
    if (node == nullptr || APP->scene == nullptr || APP->scene->rack == nullptr) { return nullptr; }
    const std::int64_t mainId = node->uiMainId();
    return mainId < 0 ? nullptr : APP->scene->rack->getModule(mainId);
}

inline void noteControlChange(const rack::engine::Module* module)
{
    const auto* mainWidget = mainWidgetOf(module);
    if (mainWidget == nullptr) { return; }
    auto* main = dynamic_cast<Node*>(mainWidget->module);
    if (main != nullptr) { main->noteControlChange(); }
}
