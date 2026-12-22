#pragma once

#include <memory>
#include <optional>

#include "../helpers/CvIndicator.hpp"
#include "Switch.hpp"

namespace comp {

inline constexpr const char* kLcdFont = "res/fonts/KodeMono/KodeMono-SemiBold.ttf";
inline constexpr float kLcdTextSize = 10.5F;

inline constexpr float kLcdHeight = 12.4F;
inline constexpr float kLcdCellWidth = 19.2F;
inline constexpr float kLcdWideWidth = 52.0F;

inline rack::math::Rect lcdBox(rack::math::Vec centre, rack::math::Vec size)
{ return {centre.minus(size.mult(0.5F)), size}; }

inline void drawLcdBackground(NVGcontext* vg, rack::math::Vec size, NVGcolor fill)
{
    nvgBeginPath(vg);
    nvgRoundedRect(vg, 0.0F, 0.0F, size.x, size.y, 3.0F);
    nvgFillColor(vg, fill);
    nvgFill(vg);
    nvgStrokeColor(vg, palette::rgb(palette::lcdOutline));
    nvgStrokeWidth(vg, 0.8F);
    nvgStroke(vg);
}

inline void drawLcdBackground(NVGcontext* vg, rack::math::Vec size)
{ drawLcdBackground(vg, size, palette::rgb(palette::lcdBackground.forTheme(currentTheme()))); }

inline void drawLcdText(NVGcontext* vg,
                        std::string_view text,
                        rack::math::Vec anchor,
                        float fontSize,
                        NVGcolor color,
                        int align = NVG_ALIGN_CENTER)
{
    const auto face = loadPluginFont(kLcdFont);
    if (!face || text.empty()) { return; }

    nvgSave(vg);
    nvgFontFaceId(vg, face->handle);
    nvgFontSize(vg, fontSize);
    nvgTextLetterSpacing(vg, 0.0F);
    nvgTextAlign(vg, align | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, color);
    nvgText(vg, anchor.x, anchor.y, text.data(), text.data() + text.size());
    nvgRestore(vg);
}

inline void drawLcdText(NVGcontext* vg,
                        std::string_view text,
                        rack::math::Vec center,
                        float fontSize = kLcdTextSize,
                        std::uint8_t alpha = 0xffU)
{
    drawLcdText(vg, text, center, fontSize,
                palette::rgb(palette::panelText.forTheme(currentTheme()), alpha));
}

inline NVGcolor lcdTextColor(const std::optional<helper::CvCount>& moved)
{
    if (!moved) { return palette::rgb(palette::panelText.forTheme(currentTheme())); }
    const auto& color = moved->clamped ? palette::lcdCvIndicatorClamped : palette::lcdCvIndicator;
    return palette::rgb(color.forTheme(currentTheme()));
}

inline rack::engine::Module& previewModule(std::unique_ptr<rack::engine::Module>& preview,
                                           rack::widget::Widget& widget)
{
    if (!preview) {
        preview.reset(
            widget.getAncestorOfType<rack::app::ModuleWidget>()->getModel()->createModule());
    }
    return *preview;
}

}  // namespace comp
