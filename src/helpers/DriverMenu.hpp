#pragma once

#include <rack.hpp>

#include <cstddef>

template <typename Main>
void appendDriverMenu(rack::ui::Menu* menu, Main* main, bool phasor)
{
    using ResetMode = typename Main::ResetMode;
    using DurationMode = typename Main::ClockDurationMode;
    menu->addChild(new rack::ui::MenuSeparator);
    if (phasor) {
        menu->addChild(rack::createBoolMenuItem(
            "Connect begin and end (Phasor)", "", [main] { return main->connectEnds(); },
            [main](bool enabled) { main->setConnectEnds(enabled); }));
        menu->addChild(rack::createBoolMenuItem(
            "Rebase on reset (Phasor)", "", [main] { return main->rebaseOnReset(); },
            [main](bool enabled) { main->setRebaseOnReset(enabled); }));
        return;
    }
    menu->addChild(rack::createIndexSubmenuItem(
        "Reset mode (Clock)", {"Next clock", "Instant"},
        [main] { return static_cast<std::size_t>(main->resetMode()); },
        [main](std::size_t mode) {
            if (mode <= static_cast<std::size_t>(ResetMode::Instant)) {
                main->setResetMode(static_cast<ResetMode>(mode));
            }
        }));
    menu->addChild(rack::createBoolMenuItem(
        "Negative Next steps backward (Clock)", "", [main] { return main->allowReverse(); },
        [main](bool enabled) { main->setAllowReverse(enabled); }));
    menu->addChild(rack::createIndexSubmenuItem(
        "Gate duration (Clock)", {"Milliseconds", "Fraction of clock"},
        [main] { return static_cast<std::size_t>(main->clockDurationMode()); },
        [main](std::size_t mode) {
            if (mode <= static_cast<std::size_t>(DurationMode::Fraction)) {
                main->setClockDurationMode(static_cast<DurationMode>(mode));
            }
        }));
}
