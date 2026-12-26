#pragma once

#include "Groover.hpp"

struct PanelChannel {
    const Groover* main;
    int index;

    [[nodiscard]] std::string label() const
    { return index < 0 ? "Channel" : Groover::channelLabel(index, name()); }

    [[nodiscard]] std::string shortLabel() const
    { return index < 0 ? "--" : Groover::channelShortLabel(index, name()); }

    [[nodiscard]] bool plays() const
    { return main != nullptr && index >= 0 && index < main->displayVoices(); }

    [[nodiscard]] bool gate() const
    { return main != nullptr && index >= 0 && main->displayGates().has(index); }

   private:
    [[nodiscard]] std::string name() const
    { return main != nullptr ? main->channelNames[static_cast<std::size_t>(index)] : ""; }
};
