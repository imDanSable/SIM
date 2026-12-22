#pragma once

#include <string>
#include <utility>

#include "../helpers/SegmentGeometry.hpp"
#include "Switch.hpp"
#include "WidgetConstants.hpp"

namespace comp {

struct ColumnHeader : rack::widget::Widget {
    static constexpr float kRiseMm = 4.6F;

    std::string text;

    ColumnHeader(int firstStep,
                 float centerHp,
                 float baselineY = sim_widget::kJackyStart - rack::mm2px(kRiseMm))
        : ColumnHeader(std::to_string(firstStep) + "-" +
                           std::to_string(firstStep + helper::kSegmentColumnSize - 1),
                       centerHp,
                       baselineY)
    {
    }

    ColumnHeader(std::string text, float centerHp, float baselineY)
        : ColumnHeader(std::move(text), centerHp, baselineY, NVG_ALIGN_BASELINE)
    {
    }

    ColumnHeader(std::string text, float centerHp, const rack::widget::Widget& control)
        : ColumnHeader(std::move(text), centerHp, control.box.pos.y - 1.0F, NVG_ALIGN_BOTTOM)
    {
    }

    void draw(const DrawArgs& args) override
    {
        drawSwitchLabel(args.vg, text, box.size.x * 0.5F, box.size.y, NVG_ALIGN_CENTER | vertical_,
                        {});
    }

   private:
    const int vertical_;

    ColumnHeader(std::string text, float centerHp, float y, int vertical)
        : text(std::move(text)), vertical_(vertical)
    {
        const float height = rack::mm2px(kSwitchLabelSizeMm);
        box.size = rack::math::Vec(2.0F * sim_widget::kHp, height);
        box.pos = rack::math::Vec((centerHp - 1.0F) * sim_widget::kHp, y - height);
    }
};

}  // namespace comp
