#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include "../../comp/Lcd.hpp"

namespace comp {

struct ArrLcdSelectWidget : rack::widget::OpaqueWidget {
    std::function<int()> count;
    std::function<std::string(int option)> label;
    std::function<int()> index;
    std::function<void(int option)> select;
    std::function<std::string(int option)> shortLabel;
    std::function<std::string()> title;
    std::function<std::string()> tooltip;

    void draw(const DrawArgs& args) override
    { drawLcdBackground(args.vg, box.size); }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer != 1) { return; }
        if (title) {
            drawSwitchLabel(args.vg, title(), box.size.x * 0.5F, 0.5F,
                            NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM, {});
        }
        drawLcdText(args.vg, valueText(), {box.size.x * 0.5F, box.size.y * 0.5F});
    }

    void onButton(const ButtonEvent& e) override
    {
        const bool open = e.button == GLFW_MOUSE_BUTTON_LEFT || e.button == GLFW_MOUSE_BUTTON_RIGHT;
        if (e.action != GLFW_PRESS || !open || (e.mods & RACK_MOD_MASK) != 0) {
            OpaqueWidget::onButton(e);
            return;
        }
        destroyTooltip();
        if (optionCount() > 0) { openList(); }
        e.consume(this);
    }

    void onHoverScroll(const HoverScrollEvent& e) override
    {
        if (optionCount() == 0 || !rack::settings::knobScroll) { return; }
        if (APP->scene->rackScroll->isScrolling()) { return; }
        stepBy((e.scrollDelta.y > 0.0F) ? +1 : -1);
        e.consume(this);
    }

    void onEnter(const EnterEvent& e) override
    {
        createTooltip();
        OpaqueWidget::onEnter(e);
    }

    void onLeave(const LeaveEvent& e) override
    {
        destroyTooltip();
        OpaqueWidget::onLeave(e);
    }

    void onHide(const HideEvent& e) override
    {
        destroyTooltip();
        OpaqueWidget::onHide(e);
    }

    ~ArrLcdSelectWidget() override
    { destroyTooltip(); }

   private:
    struct Tip : rack::ui::Tooltip {
        ArrLcdSelectWidget* cell = nullptr;

        void step() override
        {
            if (cell != nullptr && cell->tooltip) { text = cell->tooltip(); }
            Tooltip::step();
        }
    };

    Tip* tip_ = nullptr;

    int optionCount() const
    { return count ? count() : 0; }

    std::string valueText() const
    {
        if (optionCount() == 0 || !index) { return "--"; }
        const int current = index();
        if (shortLabel) { return shortLabel(current); }
        return label ? label(current) : std::string();
    }

    void stepBy(int direction)
    {
        const int total = optionCount();
        const int current = index();
        const int next = rack::math::eucMod(current + direction, total);
        if (next != current) { select(next); }
    }

    void openList()
    {
        rack::ui::Menu* menu = rack::createMenu();
        const int total = optionCount();
        for (int option = 0; option < total; ++option) {
            menu->addChild(rack::createCheckMenuItem(
                label(option), "", [this, option]() { return index() == option; },
                [this, option, total]() {
                    if (optionCount() != total || option < 0 || option >= total) { return; }
                    if (option != index()) { select(option); }
                }));
        }
    }

    void createTooltip()
    {
        if (!rack::settings::tooltips || tip_ != nullptr || !tooltip) { return; }
        tip_ = new Tip;
        tip_->cell = this;
        APP->scene->addChild(tip_);
    }

    void destroyTooltip()
    {
        if (tip_ == nullptr) { return; }
        APP->scene->removeChild(tip_);
        delete tip_;
        tip_ = nullptr;
    }
};

}  // namespace comp
