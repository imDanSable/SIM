#pragma once

#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "../helpers/CvIndicator.hpp"
#include "Lcd.hpp"

namespace comp {

struct LcdParam : rack::app::ParamWidget {
    std::string_view title;
    std::vector<std::string> cells;
    helper::CvSource cvSource;

    LcdParam()
    { box.size = {kLcdCellWidth, kLcdHeight}; }

    void draw(const DrawArgs& args) override
    {
        drawLcdBackground(args.vg, box.size);
        ParamWidget::draw(args);
    }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer != 1) { return; }
        drawSwitchLabel(args.vg, title, box.size.x * 0.5F, -1.0F,
                        NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM, {});
        auto* quantity = getParamQuantity();
        if (quantity == nullptr) {
            quantity = previewModule(preview_, *this).paramQuantities[paramId];
        }
        const float value = quantity->getValue();
        const auto moved = helper::cvCount(cvSource, paramId, value, quantity->getMinValue(),
                                           quantity->getMaxValue());
        drawLcdText(args.vg, cellText(moved ? moved->count : value, quantity->getMinValue()),
                    box.size.mult(0.5F), kLcdTextSize, lcdTextColor(moved));
    }

    void onButton(const ButtonEvent& e) override
    {
        ParamWidget::onButton(e);
        const bool open = e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT &&
                          (e.mods & RACK_MOD_MASK) == 0;
        if (open && getParamQuantity() != nullptr) { openList(); }
    }

    void onHoverScroll(const HoverScrollEvent& e) override
    {
        auto* quantity = getParamQuantity();
        if (quantity == nullptr || !rack::settings::knobScroll || e.scrollDelta.y == 0.0F) {
            return;
        }
        if (APP->scene->rackScroll->isScrolling()) { return; }
        set(quantity->getValue() + (e.scrollDelta.y > 0.0F ? 1.0F : -1.0F));
        e.consume(this);
    }

   private:
    std::unique_ptr<rack::engine::Module> preview_;

    static std::string valueText(float value)
    { return std::to_string(static_cast<int>(std::lround(value))); }

    std::string cellText(float value, float minValue) const
    {
        if (cells.empty()) { return valueText(value); }
        return cells[static_cast<std::size_t>(std::lround(value - minValue))];
    }

    std::string listText(float value)
    {
        auto* quantity = getParamQuantity();
        auto* labels = dynamic_cast<rack::engine::SwitchQuantity*>(quantity);
        if (labels == nullptr) { return valueText(value); }
        return labels
            ->labels[static_cast<std::size_t>(std::lround(value - quantity->getMinValue()))];
    }

    void set(float value)
    {
        auto* quantity = getParamQuantity();
        const float oldValue = quantity->getValue();
        quantity->setValue(value);
        const float newValue = quantity->getValue();
        if (newValue == oldValue) { return; }
        auto* action = new rack::history::ParamChange;
        action->name = "change " + quantity->getLabel();
        action->moduleId = module->id;
        action->paramId = paramId;
        action->oldValue = oldValue;
        action->newValue = newValue;
        APP->history->push(action);
    }

    void openList()
    {
        auto* quantity = getParamQuantity();
        rack::ui::Menu* menu = rack::createMenu();
        const int last = static_cast<int>(std::lround(quantity->getMaxValue()));
        for (int value = static_cast<int>(std::lround(quantity->getMinValue())); value <= last;
             ++value) {
            const auto v = static_cast<float>(value);
            menu->addChild(rack::createCheckMenuItem(
                listText(v), "", [this, v] { return getParamQuantity()->getValue() == v; },
                [this, v] { set(v); }));
        }
        appendContextMenu(menu);
    }
};

}  // namespace comp
