#pragma once

#include "../helpers/CurrentStep.hpp"

#include <rack.hpp>

#include <array>
#include <cstddef>

namespace comp {

inline void appendCurrentStepMenu(rack::ui::Menu* menu, CurrentStep* module)
{
    using Mapping = CurrentStep::CurrentStepMapping;
    static constexpr std::array<const char*, 3> kLabels{
        "10 V × step / max(range, length)", "10 V × step / (length − 1)", "10 V × step / length"};
    menu->addChild(new rack::ui::MenuSeparator);
    menu->addChild(rack::createIndexSubmenuItem(
        "Current Step voltage", {kLabels.begin(), kLabels.end()},
        [module] { return static_cast<std::size_t>(module->currentStepMapping()); },
        [module](std::size_t mapping) {
            module->setCurrentStepMapping(static_cast<Mapping>(mapping));
        }));
}

}  // namespace comp
