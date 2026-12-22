#pragma once

#include <rack.hpp>

#include <cstddef>
#include <vector>

#include "ChainResizePlan.hpp"
#include "Connectable.hpp"

namespace topology::chain_resize {

[[nodiscard]] inline Plan snapshotPlan(rack::app::RackWidget& rack,
                                       rack::app::ModuleWidget& widget,
                                       float newWidth,
                                       ChainSide side)
{
    std::vector<Box> others;
    for (const rack::app::ModuleWidget* other : rack.getModules()) {
        if (other != &widget) {
            others.push_back(
                {other->module->id, other->box.pos.x, other->box.pos.y, other->box.size.x});
        }
    }
    std::vector<std::int64_t> chain;
    if (const auto* connectable = dynamic_cast<const Connectable*>(widget.module)) {
        const auto topology = connectable->uiTopology();
        for (const auto& member : topology.members[static_cast<std::size_t>(side)]) {
            chain.push_back(member.moduleId);
        }
    }
    const Box own{widget.module->id, widget.box.pos.x, widget.box.pos.y, widget.box.size.x};
    return plan(own, newWidth, side, others, chain);
}

inline void setWidth(rack::app::ModuleWidget& widget, float width)
{
    widget.setSize({width, widget.box.size.y});
    if (auto* panel = dynamic_cast<rack::app::SvgPanel*>(widget.getPanel())) {
        panel->box.size.x = width;
        panel->fb->box.size.x = width;
        panel->panelBorder->box.size.x = width;
        panel->fb->setDirty();
    }
}

inline void place(rack::app::RackWidget& rack, rack::app::ModuleWidget& widget, const Plan& plan)
{
    for (const Move& move : plan.moves) {
        if (auto* other = rack.getModule(move.moduleId)) {
            other->setPosition({move.x, other->box.pos.y});
        }
    }
    rack.setModulePosForce(&widget, {plan.x, widget.box.pos.y});
}

}  // namespace topology::chain_resize
