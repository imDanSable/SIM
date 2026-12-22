#pragma once

#include <algorithm>
#include <string_view>

#include <rack.hpp>

#include "../theme/Component.hpp"
#include "../theme/Theme.hpp"
#include "Switch.hpp"

namespace comp {

struct Port : rack::app::SvgPort {
    enum class TitlePosition { Top, Left };

    std::string_view title;
    TitlePosition titlePosition{TitlePosition::Top};
    std::shared_ptr<rack::window::Font> titleFont;
    float titleY{-1.0F};

    Port()
    { refreshSvg(); }

    void setTitle(std::string_view text,
                  TitlePosition position = TitlePosition::Top,
                  std::shared_ptr<rack::window::Font> font = {})
    {
        title = text;
        titlePosition = position;
        titleFont = std::move(font);
    }

    void setTitleOffset(float y)
    { titleY = y; }

    void draw(const DrawArgs& args) override
    {
        rack::app::SvgPort::draw(args);
        if (title.empty()) { return; }
        const auto lineCount = std::count(title.begin(), title.end(), '\n') + 1;
        const float lineHeight = rack::mm2px(kSwitchLabelSizeMm) * 1.25F;
        const float textHeight = static_cast<float>(lineCount - 1) * lineHeight;
        const bool left = titlePosition == TitlePosition::Left;
        const float x = left ? -2.0F : box.size.x * 0.5F;
        float y = left ? (box.size.y - textHeight) * 0.5F : titleY - textHeight;
        const int align =
            left ? NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE : NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM;
        std::string_view remaining = title;
        while (!remaining.empty()) {
            const auto end = remaining.find('\n');
            drawSwitchLabel(args.vg, remaining.substr(0, end), x, y, align, titleFont,
                            kSwitchLabelSizeMm);
            if (end == std::string_view::npos) { break; }
            remaining.remove_prefix(end + 1);
            y += lineHeight;
        }
    }

    void step() override
    {
        rack::app::SvgPort::step();
        refreshSvg();
    }

   private:
    void refreshSvg()
    {
        if (!revision_.check()) { return; }
        setSvg(loadThemedComponent("SIMPort.svg"));
    }

    Revision revision_;
};

}  // namespace comp
