#pragma once

#include "Groover.hpp"
#include "GrooverDisplay.hpp"
#include "GrooverFrame.hpp"

#include <cmath>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

#include "../../comp/Lcd.hpp"
#include "../../comp/Switch.hpp"
#include "../../comp/WidgetConstants.hpp"

namespace groover {

constexpr float kPortRadius = 9.28F;
inline const Vec kNameSize{comp::kLcdWideWidth, comp::kLcdHeight};
constexpr float kStructureY = 34.0F;
constexpr float kColumnPitch = 34.0F;
constexpr float kGateLightGap = 16.0F;

inline Groover* grooverOf(const rack::engine::Module* module)
{
    auto* main = mainWidgetOf(module);
    return main != nullptr ? main->getModule<Groover>() : nullptr;
}

inline void strokeHairline(NVGcontext* vg)
{
    nvgStrokeColor(vg, palette::rgb(palette::panelAccent.forTheme(currentTheme()), 0x6cU));
    nvgStrokeWidth(vg, rack::mm2px(0.26F));
    nvgStroke(vg);
}

struct GrooverGateLightWidget : rack::app::LightWidget {
    explicit GrooverGateLightWidget(Vec centre)
    {
        box.size = rack::mm2px(Vec(1.0F, 1.0F));
        box.pos = centre.minus(box.size.div(2.0F));
        bgColor = palette::rgb(palette::Color::deepGray);
        borderColor = nvgRGBA(0, 0, 0, 53);
    }

    void show(bool on, std::int64_t gateAt)
    {
        const auto frame = static_cast<float>(APP->window->getLastFrameDuration());
        color = rack::componentlibrary::SCHEME_BLUE;
        color.a = std::sqrt(glow_.follow(on, gateAt, frame));
    }

   private:
    GateGlow glow_;
};

struct HoverTip {
    HoverTip() = default;
    HoverTip(const HoverTip&) = delete;
    HoverTip& operator=(const HoverTip&) = delete;
    HoverTip(HoverTip&&) = delete;
    HoverTip& operator=(HoverTip&&) = delete;
    ~HoverTip()
    { hide(); }

    void show(std::function<std::string()> text)
    {
        if (!rack::settings::tooltips || tip_ != nullptr) { return; }
        tip_ = new Tip;
        tip_->source = std::move(text);
        APP->scene->addChild(tip_);
    }

    void hide()
    {
        if (tip_ == nullptr) { return; }
        APP->scene->removeChild(tip_);
        delete tip_;
        tip_ = nullptr;
    }

   private:
    struct Tip : rack::ui::Tooltip {
        std::function<std::string()> source;

        void step() override
        {
            text = source();
            visible = !text.empty();
            Tooltip::step();
        }
    };

    Tip* tip_ = nullptr;
};

inline void drawGroupHeader(NVGcontext* vg,
                            std::string_view text,
                            float height,
                            float lineEnd,
                            int arrows = 0)
{
    comp::drawSwitchLabel(vg, text, 0.0F, height, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, {});
    const auto font = comp::fontOrbitron();
    if (!font) { return; }
    nvgSave(vg);
    nvgFontSize(vg, height);
    nvgFontFaceId(vg, font->handle);
    float x = nvgTextBounds(vg, 0.0F, 0.0F, text.data(), text.data() + text.size(), nullptr) +
              rack::mm2px(1.0F);
    const float y = height * 0.65F;
    const float halfBase = height * 0.4F;
    const float length = height * 0.6F;
    const float gap = height * 0.3F;
    const float lead = rack::mm2px(1.5F);
    const float arrowsX = x + lead + gap;
    nvgBeginPath(vg);
    if (arrows > 0) {
        nvgMoveTo(vg, x, y);
        nvgLineTo(vg, x + lead, y);
        x = arrowsX + static_cast<float>(arrows) * (length + gap);
    }
    if (x < lineEnd) {
        nvgMoveTo(vg, x, y);
        nvgLineTo(vg, lineEnd, y);
    }
    strokeHairline(vg);
    nvgBeginPath(vg);
    for (int arrow = 0; arrow < arrows; ++arrow) {
        const float left = arrowsX + static_cast<float>(arrow) * (length + gap);
        nvgMoveTo(vg, left, y - halfBase);
        nvgLineTo(vg, left + length, y);
        nvgLineTo(vg, left, y + halfBase);
        nvgClosePath(vg);
    }
    nvgFillColor(vg, palette::rgb(palette::panelText.forTheme(currentTheme())));
    nvgFill(vg);
    nvgRestore(vg);
}

inline void traceBrackets(NVGcontext* vg, float offset, float top, float bottom, float outerTick)
{
    constexpr float kTick = 2.0F;
    for (const float side : {-1.0F, 1.0F}) {
        const float x = side * offset;
        nvgMoveTo(vg, x - side * kTick, top);
        nvgLineTo(vg, x + side * outerTick, top);
        nvgMoveTo(vg, x, top);
        nvgLineTo(vg, x, bottom);
        nvgMoveTo(vg, x - side * kTick, bottom);
        nvgLineTo(vg, x + side * outerTick, bottom);
    }
}

}  // namespace groover
