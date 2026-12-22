#pragma once

#include "Groover.hpp"

struct HeldChannel {
    const Groover* main;
    int seat;

    [[nodiscard]] std::string label(const char* unseated) const
    { return seat < 0 ? unseated : Groover::channelLabel(seat, name()); }

    [[nodiscard]] std::string shortLabel() const
    { return seat < 0 ? "--" : Groover::channelShortLabel(seat, name()); }

    [[nodiscard]] bool plays() const
    { return main != nullptr && seat >= 0 && seat < main->displayVoices(); }

    [[nodiscard]] bool gate() const
    { return main != nullptr && seat >= 0 && main->displayGates().has(seat); }

   private:
    [[nodiscard]] std::string name() const
    { return main != nullptr ? main->channelNames[static_cast<std::size_t>(seat)] : ""; }
};
