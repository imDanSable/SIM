#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <rack.hpp>

#include "../plugin.hpp"
#include "../theme/Component.hpp"
#include "../theme/Palette.hpp"
#include "../theme/Theme.hpp"
#include "../topology/ControlNotice.hpp"

namespace comp {

enum class LabelSide : std::uint8_t { Top, Right, Bottom, Left };

inline std::shared_ptr<rack::window::Font> loadPluginFont(const char* pluginRelativePath)
{
    if (APP == nullptr || APP->window == nullptr || pluginRelativePath == nullptr) { return {}; }
    return APP->window->loadFont(rack::asset::plugin(pluginInstance, pluginRelativePath));
}

inline std::shared_ptr<rack::window::Font> fontOrbitron()
{ return loadPluginFont("res/fonts/Orbitron/Orbitron Medium.ttf"); }

inline std::shared_ptr<rack::window::Font> fontSemiBold()
{ return loadPluginFont("res/fonts/NotoSans/NotoSans-SemiBold.ttf"); }

inline constexpr float kSwitchLabelSizeMm = 2.46944F;

inline std::uint32_t packSvgColor(NVGcolor color)
{
    const auto channel = [](float value) {
        return static_cast<std::uint32_t>(std::clamp(value, 0.0F, 1.0F) * 255.0F);
    };
    return (channel(color.a) << 24U) | (channel(color.b) << 16U) | (channel(color.g) << 8U) |
           channel(color.r);
}

inline void drawHalo(const rack::widget::Widget::DrawArgs& args,
                     rack::math::Vec center,
                     float radius,
                     NVGcolor light)
{
    if (args.fb || settings::haloBrightness <= 0.0F) { return; }

    const float outerRadius = radius + std::min(radius * 4.0F, 15.0F);
    const NVGcolor innerColor = rack::color::mult(light, settings::haloBrightness);

    nvgBeginPath(args.vg);
    nvgRect(args.vg, center.x - outerRadius, center.y - outerRadius, 2.0F * outerRadius,
            2.0F * outerRadius);
    nvgFillPaint(args.vg, nvgRadialGradient(args.vg, center.x, center.y, radius, outerRadius,
                                            innerColor, palette::transparent));
    nvgFill(args.vg);
}

struct SvgRgbLight : rack::widget::SvgWidget {
    NVGcolor lightColor = palette::transparent;
    float lightWidth = 17.25F;
    float lightHeight = 6.5F;

    SvgRgbLight() : SvgRgbLight("res/components/SIMHorizontalLightMask.svg", 17.25F, 6.5F) {}

    SvgRgbLight(std::string_view maskPath, float width, float height)
        : lightWidth(width), lightHeight(height)
    {
        maskPath_ = maskPath;
        reloadMask();
    }

    void reloadMask()
    { setSvg(loadPluginSvg(std::string(maskPath_))); }

    void draw(const DrawArgs&) override {}

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer == 1 && svg) {
            nvgSave(args.vg);
            nvgGlobalCompositeBlendFunc(args.vg, NVG_ONE_MINUS_DST_COLOR, NVG_ONE);
            for (auto* shape = svg->handle->shapes; shape; shape = shape->next) {
                shape->fill.type = NSVG_PAINT_COLOR;
                shape->fill.color = packSvgColor(lightColor);
            }
            rack::window::svgDraw(args.vg, svg->handle);
            if (lightColor.a > 0.0F) {
                drawHalo(args, box.size.div(2.0F), std::min(lightWidth, lightHeight) / 2.0F,
                         lightColor);
            }
            nvgRestore(args.vg);
        }
        Widget::drawLayer(args, layer);
    }

    void setColor(palette::Color color)
    { lightColor = palette::rgb(color, palette::kSwitchGlowAlpha); }

   private:
    std::string_view maskPath_;
};

inline void drawSwitchLabel(NVGcontext* vg,
                            std::string_view text,
                            float x,
                            float y,
                            int align,
                            const std::shared_ptr<rack::window::Font>& font,
                            float fontSizeMm = 0.0F)
{
    if (vg == nullptr || text.empty()) { return; }

    const std::shared_ptr<rack::window::Font> face = font ? font : fontOrbitron();
    if (!face) { return; }

    const float sizeMm = (fontSizeMm > 0.0F) ? fontSizeMm : kSwitchLabelSizeMm;
    const NVGcolor fill = palette::rgb(palette::panelText.forTheme(currentTheme()));

    nvgSave(vg);
    nvgFontSize(vg, rack::mm2px(sizeMm));
    nvgFontFaceId(vg, face->handle);
    nvgTextAlign(vg, align);
    nvgFillColor(vg, fill);
    nvgTextLetterSpacing(vg, 0.0F);
    const std::string s(text);
    nvgText(vg, x, y, s.c_str(), nullptr);
    nvgRestore(vg);
}

template <class Derived, std::size_t N>
struct ThemedSwitch : rack::app::SvgSwitch {
    std::string_view title;
    LabelSide titleSide = LabelSide::Right;
    std::shared_ptr<rack::window::Font> titleFont;
    float titleFontSizeMm = 0.0F;
    float titleGap = 1.0F;

    ThemedSwitch()
    {
        momentary = false;
        latch = false;
        refreshFrames();
        if constexpr (requires { Derived::kGlowColors; }) {
            if constexpr (requires { Derived::kLightMask; }) {
                glowLight_ = new SvgRgbLight(Derived::kLightMask, Derived::kLightWidth,
                                             Derived::kLightHeight);
            }
            else {
                glowLight_ = new SvgRgbLight;
            }
            centerGlow();
            addChild(glowLight_);
            updateGlowLight();
        }
    }

    void setTitle(std::string_view text,
                  LabelSide side = LabelSide::Right,
                  std::shared_ptr<rack::window::Font> font = {},
                  float fontSizeMm = 0.0F)
    {
        title = text;
        titleSide = side;
        titleFont = std::move(font);
        titleFontSizeMm = fontSizeMm;
    }

    void step() override
    {
        rack::app::SvgSwitch::step();
        refreshFrames();
        updateGlowLight();
    }

    void onChange(const ChangeEvent& event) override
    {
        rack::app::SvgSwitch::onChange(event);
        noteControlChange(module);
    }

    void draw(const DrawArgs& args) override
    {
        rack::app::SvgSwitch::draw(args);
        drawTitle(args.vg);
    }

    void showPreview(int index)
    {
        previewIndex_ = index;
        setActiveFrame();
        updateGlowLight();
    }

   protected:
    void drawTitle(NVGcontext* vg)
    {
        if (title.empty()) { return; }

        float x = 0.0F;
        float y = 0.0F;
        int align = NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE;
        switch (titleSide) {
            case LabelSide::Right:
                x = box.size.x + titleGap;
                y = box.size.y * 0.5F;
                align = NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE;
                break;
            case LabelSide::Left:
                x = -titleGap;
                y = box.size.y * 0.5F;
                align = NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE;
                break;
            case LabelSide::Top:
                x = box.size.x * 0.5F;
                y = -titleGap;
                align = NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM;
                break;
            case LabelSide::Bottom:
                x = box.size.x * 0.5F;
                y = box.size.y + titleGap;
                align = NVG_ALIGN_CENTER | NVG_ALIGN_TOP;
                break;
        }
        drawSwitchLabel(vg, title, x, y, align, titleFont, titleFontSizeMm);
    }

   private:
    void updateGlowLight()
    {
        if constexpr (requires { Derived::kGlowColors; }) {
            if (glowLight_ == nullptr) { return; }

            int index = previewIndex_;
            if (auto* quantity = getParamQuantity()) {
                index =
                    static_cast<int>(std::round(quantity->getValue() - quantity->getMinValue()));
            }
            glowLight_->setColor(Derived::kGlowColors.at(
                static_cast<size_t>(std::clamp(index, 0, static_cast<int>(N) - 1))));
        }
    }

    void centerGlow()
    {
        if (glowLight_ != nullptr) {
            glowLight_->box.pos = box.size.minus(glowLight_->box.size).div(2.0F);
        }
    }

    void refreshFrames()
    {
        if (!revision_.check()) { return; }

        frames.clear();
        for (const auto name : Derived::kFrameNames) {
            addFrame(loadThemedComponent(name));
        }
        setActiveFrame();

        const rack::math::Vec size = sw->box.size;
        if (size.x != box.size.x || size.y != box.size.y) {
            box.pos = box.pos.plus(box.size.minus(size).div(2.0F));
            box.size = size;
            fb->box.size = size;
            shadow->box.size = size;
            shadow->box.pos = rack::math::Vec(0.0F, size.y * 0.10F);
        }
        if (glowLight_ != nullptr) {
            glowLight_->reloadMask();
            centerGlow();
        }
        fb->setDirty();
    }

    void setActiveFrame()
    {
        int index = previewIndex_;
        if (auto* quantity = getParamQuantity()) {
            index = static_cast<int>(std::round(quantity->getValue() - quantity->getMinValue()));
        }
        sw->setSvg(frames.at(static_cast<size_t>(std::clamp(index, 0, static_cast<int>(N) - 1))));
    }

    SvgRgbLight* glowLight_ = nullptr;
    int previewIndex_ = 0;
    Revision revision_;
};

}  // namespace comp
