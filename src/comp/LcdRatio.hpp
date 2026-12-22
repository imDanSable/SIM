#pragma once

#include <cmath>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "../helpers/RatioEdit.hpp"
#include "Lcd.hpp"
#include "Port.hpp"
#include "WidgetConstants.hpp"

namespace comp {

struct LcdRatio : rack::widget::OpaqueWidget {
    std::string title;
    std::span<const int> ranges;

    static inline const rack::math::Vec kSize{kLcdWideWidth, rack::mm2px(6.0F)};

    LcdRatio(rack::engine::Module* module,
             int numeratorParamId,
             int denominatorParamId,
             int numeratorInputId,
             int denominatorInputId)
        : module_(module),
          numeratorParamId_(numeratorParamId),
          denominatorParamId_(denominatorParamId),
          numeratorInputId_(numeratorInputId),
          denominatorInputId_(denominatorInputId)
    { box.size = kSize; }

    void draw(const DrawArgs& args) override
    { drawLcdBackground(args.vg, box.size); }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer != 1) { return; }
        drawSwitchLabel(args.vg, title, box.size.x * 0.5F, -4.0F,
                        NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM, {});
        drawValue(args.vg, numeratorParamId_, numeratorInputId_, 0.25F);
        drawLcdText(args.vg, ":", {box.size.x * 0.5F, box.size.y * 0.5F}, kFontSize);
        drawValue(args.vg, denominatorParamId_, denominatorInputId_, 0.75F);
    }

    void onHoverScroll(const HoverScrollEvent& e) override
    {
        if (!helper::ratioScrolls(module_, rack::settings::knobScroll, e.scrollDelta.y)) { return; }
        if (APP->scene->rackScroll->isScrolling()) { return; }
        const int paramId = paramAt(e.pos);
        edit(paramId, helper::ratioNotch(module_->params[paramId].getValue(), e.scrollDelta.y));
        e.consume(this);
    }

    void onButton(const ButtonEvent& e) override
    {
        OpaqueWidget::onButton(e);
        if (module_ == nullptr || e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) {
            return;
        }
        openMenu(paramAt(e.pos));
    }

   private:
    static constexpr float kFontSize = 15.0F;

    rack::engine::Module* module_;
    int numeratorParamId_;
    int denominatorParamId_;
    int numeratorInputId_;
    int denominatorInputId_;
    std::unique_ptr<rack::engine::Module> preview_;

    void drawValue(NVGcontext* vg, int paramId, int inputId, float x)
    {
        const rack::math::Vec center{box.size.x * x, box.size.y * 0.5F};
        auto& module = module_ != nullptr ? *module_ : previewModule(preview_, *this);
        const auto ratio = helper::ratioCv(module, paramId, inputId, 0);
        const int shown = ratio.value();
        const auto moved = helper::cvCount(std::round(ratio.setting), static_cast<float>(shown),
                                           ratio.low, ratio.high);
        drawLcdText(vg, std::to_string(shown), center, kFontSize, lcdTextColor(moved));
    }

    int paramAt(rack::math::Vec pos) const
    { return helper::ratioParamAt(pos.x, box.size.x, numeratorParamId_, denominatorParamId_); }

    int value(int paramId) const
    { return static_cast<int>(std::lround(module_->params[paramId].getValue())); }

    std::pair<int, int> stored() const
    { return {value(numeratorParamId_), value(denominatorParamId_)}; }

    void edit(int paramId, float newValue)
    {
        if (auto step = helper::setRatio(*module_, paramId, newValue)) {
            APP->history->push(step.release());
        }
    }

    void openMenu(int paramId)
    {
        auto* quantity = module_->getParamQuantity(paramId);
        auto* menu = rack::createMenu();
        if (!ranges.empty()) {
            menu->addChild(rack::createMenuLabel("Range"));
            for (const int size : ranges) {
                menu->addChild(rack::createCheckMenuItem(
                    std::to_string(size), "",
                    [quantity, size] { return helper::ratioRange(*quantity) == size; },
                    [quantity, size] { helper::setRatioRange(*quantity, size); }));
            }
            menu->addChild(new rack::ui::MenuSeparator);
        }
        const bool left = paramId == numeratorParamId_;
        const auto [numerator, denominator] = stored();
        const auto last = static_cast<int>(std::lround(quantity->maxValue));
        for (auto v = static_cast<int>(std::lround(quantity->minValue)); v <= last; ++v) {
            menu->addChild(rack::createCheckMenuItem(
                helper::ratioChoice(left, v, numerator, denominator), "",
                [this, paramId, v] { return value(paramId) == v; },
                [this, paramId, v] { edit(paramId, static_cast<float>(v)); }));
        }
    }
};

inline LcdRatio* addRatioLcd(rack::app::ModuleWidget* widget,
                             float y,
                             std::string_view title,
                             int numeratorParamId,
                             int denominatorParamId,
                             int numeratorInputId,
                             int denominatorInputId)
{
    using sim_widget::kHp;
    auto* display = new LcdRatio(widget->module, numeratorParamId, denominatorParamId,
                                 numeratorInputId, denominatorInputId);
    display->title = title;
    display->box = lcdBox(rack::math::Vec(2.0F * kHp, y), LcdRatio::kSize);
    widget->addChild(display);
    const float jackY = y + sim_widget::kJackySpace;
    widget->addInput(rack::createInputCentered<Port>(rack::math::Vec(kHp, jackY), widget->module,
                                                     numeratorInputId));
    widget->addInput(rack::createInputCentered<Port>(rack::math::Vec(3.0F * kHp, jackY),
                                                     widget->module, denominatorInputId));
    return display;
}

}  // namespace comp
