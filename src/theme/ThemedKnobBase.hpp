#pragma once

#include <functional>
#include <numbers>
#include <optional>
#include <rack.hpp>
#include <string_view>
#include <utility>

#include "../comp/Switch.hpp"
#include "../helpers/Changed.hpp"
#include "../helpers/CvIndicator.hpp"
#include "Component.hpp"
#include "Palette.hpp"
#include "Theme.hpp"

struct ThemedKnobBase : rack::app::SvgKnob {
    std::string_view title;
    helper::CvSource cvSource;
    bool cvWraps = false;
    struct CvArcSize {
        float radius;
        float stroke;
    } cvArcSize{};

    ThemedKnobBase(std::string_view foregroundName,
                   std::string_view backgroundName,
                   std::string_view fixedOverlayName = {})
        : foregroundName_(foregroundName),
          backgroundName_(backgroundName),
          fixedOverlayName_(fixedOverlayName),
          background_(new rack::widget::SvgWidget),
          fixedOverlay_(fixedOverlayName.empty() ? nullptr : new rack::widget::SvgWidget)
    {
        minAngle = -0.8F * std::numbers::pi_v<float>;
        maxAngle = 0.8F * std::numbers::pi_v<float>;
        smooth = false;
        fb->addChildBelow(background_, tw);
        if (fixedOverlay_ != nullptr) { fb->addChildAbove(fixedOverlay_, tw); }
        refreshSvg();
    }

    void setTitle(std::string_view text)
    { title = text; }

    void draw(const DrawArgs& args) override
    {
        rack::app::SvgKnob::draw(args);
        if (title.empty()) { return; }
        comp::drawSwitchLabel(args.vg, title, box.size.x * 0.5F, -1.0F,
                              NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM, {}, comp::kSwitchLabelSizeMm);
    }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        rack::app::SvgKnob::drawLayer(args, layer);
        if (layer == 1 && cvSource) { drawCvArc(args.vg); }
    }

    void step() override
    {
        const auto* quantity = getParamQuantity();
        if (quantity != nullptr && bounds_.take({quantity->minValue, quantity->maxValue})) {
            onChange(ChangeEvent{});
        }
        rack::app::SvgKnob::step();
        refreshSvg();
    }

   protected:
    [[nodiscard]] virtual float pointedValue(rack::engine::ParamQuantity& quantity)
    { return quantity.getValue(); }

   private:
    void drawCvArc(NVGcontext* vg)
    {
        rack::engine::ParamQuantity* quantity = getParamQuantity();
        if (quantity == nullptr) { return; }
        const std::optional<float> end = cvSource(paramId, quantity->getValue());
        if (!end) { return; }
        const std::optional<helper::CvArc> arc =
            helper::cvArc(pointedValue(*quantity), *end, quantity->getMinValue(),
                          quantity->getMaxValue(), minAngle, maxAngle, cvWraps);
        if (!arc) { return; }
        nvgBeginPath(vg);
        nvgArc(vg, box.size.x * 0.5F, box.size.y * 0.5F, cvArcSize.radius, arc->from, arc->to,
               arc->clockwise ? NVG_CW : NVG_CCW);
        nvgStrokeWidth(vg, cvArcSize.stroke);
        nvgStrokeColor(
            vg, palette::rgb(arc->clamped ? palette::cvIndicatorClamped : palette::cvIndicator));
        nvgStroke(vg);
    }

    void refreshSvg()
    {
        if (!revision_.check()) { return; }
        setSvg(loadThemedComponent(foregroundName_));
        background_->setSvg(loadThemedComponent(backgroundName_));
        if (fixedOverlay_ != nullptr) {
            fixedOverlay_->setSvg(loadThemedComponent(fixedOverlayName_));
        }
    }

    std::string_view foregroundName_;
    std::string_view backgroundName_;
    std::string_view fixedOverlayName_;
    rack::widget::SvgWidget* background_;
    rack::widget::SvgWidget* fixedOverlay_;
    helper::Changed<std::pair<float, float>> bounds_;
    Revision revision_;
};
