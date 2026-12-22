#pragma once

#include <string_view>

#include "Switch.hpp"

namespace comp {

struct AnchoredLabel : rack::widget::Widget {
    std::string_view text;
    int align = NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE;

    AnchoredLabel(std::string_view text,
                  float x,
                  float centreY,
                  int align = NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE)
        : text(text), align(align)
    {
        box.pos = rack::math::Vec(x, centreY);
        box.size = rack::math::Vec(1.0F, 1.0F);
    }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer != 1) { return; }
        drawSwitchLabel(args.vg, text, 0.0F, 0.0F, align, {});
    }
};

}  // namespace comp
