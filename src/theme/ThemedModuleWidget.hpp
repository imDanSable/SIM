#pragma once

#include <rack.hpp>

#include "../plugin.hpp"
#include "Component.hpp"
#include "Theme.hpp"

struct ThemedModuleWidget : rack::app::ModuleWidget {
    explicit ThemedModuleWidget(std::string panelName) : panelName_(std::move(panelName))
    { ThemedModuleWidget::refreshPanel(); }

    void step() override
    {
        rack::app::ModuleWidget::step();
        if (revision_.check()) { refreshPanel(); }
    }

    void appendContextMenu(rack::ui::Menu* menu) override
    {
        menu->addChild(new rack::ui::MenuSeparator);
        menu->addChild(rack::createIndexSubmenuItem(
            "Theme", {"Vapor", "Dark", "Light"},
            []() { return static_cast<size_t>(currentTheme()); },
            [](size_t index) { setTheme(static_cast<ThemeId>(index)); }));
    }

   protected:
    virtual void refreshPanel()
    {
        auto* panel = new rack::app::SvgPanel;
        panel->setBackground(loadPluginSvg(panelAsset(panelName_)));
        setPanel(panel);
        revision_.setToCurrent();
    }

   private:
    std::string panelName_;
    Revision revision_;
};
