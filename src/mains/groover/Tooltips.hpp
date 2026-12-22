#pragma once

#include <string>

#include "../../plugin.hpp"

inline bool hideHints = false;

template <typename Base>
struct HelpfulDescription : Base {
    std::string getDescription() override
    { return hideHints ? std::string() : Base::getDescription(); }
};

using HelpfulPortInfo = HelpfulDescription<rack::engine::PortInfo>;

inline void appendHints(rack::ui::Menu* menu)
{
    menu->addChild(rack::createCheckMenuItem(
        "Helpful tooltips and (?) marks", "", [] { return !hideHints; },
        [] { hideHints = false; }));
    menu->addChild(rack::createCheckMenuItem(
        "Functional tooltips only", "", [] { return hideHints; }, [] { hideHints = true; }));
}
