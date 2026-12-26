#pragma once

#include "GrooverChoke.hpp"
#include "GrooverPickerRows.hpp"
#include "PanelChannel.hpp"
#include "Tooltips.hpp"

#include <optional>
#include <string>
#include <string_view>

struct GrooverChokeLists {
    GrooverChoke* choke;
    const Groover* main;

    struct Row {
        bool choked;
        int channel;

        bool operator==(const Row&) const = default;
    };
    [[nodiscard]] static std::optional<Row> rowAt(Vec point, float width, float chokedX)
    {
        const bool choked = point.x >= chokedX;
        if (!choked && point.x >= width) { return std::nullopt; }
        int channel = 0;
        while (channel < GrooverChoke::kChannels - 1 && point.y >= groover::rowEnd(channel)) {
            ++channel;
        }
        return Row{choked, channel};
    }

    [[nodiscard]] int picked() const
    { return main != nullptr ? main->shownLayer() : -1; }

    void toggle(int target) const
    {
        const int choker = picked();
        if (choker < 0 || target == choker) { return; }
        auto* action = new ToggleAction;
        action->name = "toggle choke";
        action->moduleId = choke->id;
        action->choker = choker;
        action->target = target;
        choke->toggle(choker, target);
        APP->history->push(action);
    }

    [[nodiscard]] std::string chokerTip(int channel) const
    {
        if (!hideHints && !connected() && PanelChannel{main, channel}.plays()) {
            return label(channel) + "\nClick to pick it, then click what it chokes";
        }
        return withNames(channel, " chokes ", choke->targets(channel));
    }

    [[nodiscard]] std::string chokedTip(int channel) const
    {
        helper::VoiceMask chokers;
        for (int choker = 0; choker < GrooverChoke::kChannels; ++choker) {
            if (choke->targets(choker).has(channel)) { chokers |= helper::VoiceMask::of(choker); }
        }
        std::string text = withNames(channel, " choked by ", chokers);
        const int choker = picked();
        if (hideHints || choker < 0) { return text; }
        if (channel == choker) { text += "\nA channel can't choke itself"; }
        else if (!connected()) {
            text += "\nClick: " + label(choker) + " chokes it";
        }
        return text;
    }

   private:
    struct ToggleAction : rack::history::ModuleAction {
        int choker = 0;
        int target = 0;

        void undo() override
        {
            auto* choke = dynamic_cast<GrooverChoke*>(APP->engine->getModule(moduleId));
            if (choke != nullptr) { choke->toggle(choker, target); }
        }
        void redo() override
        { undo(); }
    };

    [[nodiscard]] std::string label(int channel) const
    { return PanelChannel{main, channel}.label(); }

    [[nodiscard]] bool connected() const
    {
        helper::VoiceMask any;
        for (int choker = 0; choker < GrooverChoke::kChannels; ++choker) {
            any |= choke->targets(choker);
        }
        return any.any();
    }

    [[nodiscard]] std::string withNames(int channel,
                                        std::string_view verb,
                                        helper::VoiceMask others) const
    {
        std::string text = label(channel);
        std::string_view separator = verb;
        for (const int other : others) {
            text.append(separator).append(label(other));
            separator = ", ";
        }
        return text;
    }
};
