#pragma once

#include "../../comp/Lcd.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../theme/ThemedModuleWidget.hpp"
#include "../../topology/SatelliteMenu.hpp"
#include "MftSatellite.hpp"

struct MftSatelliteLcdWidget : rack::widget::OpaqueWidget {
    MftSatellite* module;

    explicit MftSatelliteLcdWidget(MftSatellite* source) : module(source)
    {
        box = comp::lcdBox(rack::math::Vec(2.0F * sim_widget::kHp, sim_widget::kDisplayY),
                           {comp::kLcdWideWidth, comp::kLcdHeight});
    }

    void draw(const DrawArgs& args) override
    { comp::drawLcdBackground(args.vg, box.size); }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer != 1) { return; }
        std::string label = "--";
        if (module != nullptr) {
            label = Mft::kGestureLabels[static_cast<int>(module->gesture)];
            if (!module->poly()) { label = std::to_string(module->bank + 1) + " " + label; }
        }
        comp::drawLcdText(args.vg, label, box.size.mult(0.5F), comp::kLcdTextSize,
                          module && module->uiLink().home >= 0 ? 0xffU : 0x66U);
    }

    void onButton(const ButtonEvent& e) override
    {
        if (!module || module->poly() || e.action != GLFW_PRESS ||
            e.button != GLFW_MOUSE_BUTTON_LEFT || (e.mods & RACK_MOD_MASK) != 0) {
            return;
        }
        auto* menu = rack::createMenu();
        for (int i = 0; i < Mft::kBanks; ++i) {
            menu->addChild(createCheckMenuItem(
                "Bank " + std::to_string(i + 1), "",
                [selected = module->bank, i] { return selected == i; },
                [id = module->id, i] { requestSatelliteChoice(id, MftSatellite::kBankKey, i); }));
        }
        e.consume(this);
    }
};

struct MftSatelliteWidget : ThemedModuleWidget {
    MftSatelliteWidget(const char* panel, MftSatellite* source) : ThemedModuleWidget(panel)
    {
        setModule(source);
        addChild(new MftSatelliteLcdWidget(source));
    }

    void appendContextMenu(Menu* menu) override
    {
        ThemedModuleWidget::appendContextMenu(menu);
        auto* source = getModule<MftSatellite>();
        if (!source) { return; }
        menu->addChild(createIndexSubmenuItem(
            "Gesture", {Mft::kGestureLabels.begin(), Mft::kGestureLabels.end()},
            [gesture = source->gesture] { return static_cast<size_t>(gesture); },
            [id = source->id](size_t index) {
                requestSatelliteChoice(id, MftSatellite::kGestureKey, static_cast<int>(index));
            }));
        appendSatelliteMenu(menu, source);
    }
};
