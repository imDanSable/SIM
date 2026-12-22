#pragma once

#include <algorithm>
#include <cstdint>

#include <rack.hpp>

#include "../helpers/SegmentGeometry.hpp"
#include "../theme/Palette.hpp"
#include "WidgetConstants.hpp"

namespace comp {

struct SegmentState {
    enum class ActiveStyle : std::uint8_t { Ordinary, Alternate };

    std::uint64_t marked = 0xffffU;
    std::uint8_t maximum = 16;
    std::uint8_t active = 0;
    ActiveStyle activeStyle = ActiveStyle::Ordinary;

    [[nodiscard]] bool operator==(const SegmentState&) const = default;
};

class Segment : public rack::widget::Widget {
   public:
    explicit Segment(bool browserPreview = false) : browserPreview_(browserPreview) {}

    bool drawActive = true;

    void setState(SegmentState state)
    {
        if (state == state_) { return; }
        state_ = state;
    }

    void draw(const DrawArgs& args) override
    { drawLayer(args, 0); }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer != 0) { return; }

        if (browserPreview_) {
            drawState(args.vg, {.marked = helper::segmentMask(3, 11, 16), .active = 6}, drawActive);
            return;
        }
        drawState(args.vg, state_, drawActive);
    }

   private:
    static constexpr std::uint8_t kColumnSize = helper::kSegmentColumnSize;
    static void drawLine(NVGcontext* context,
                         std::uint8_t column,
                         std::uint8_t start,
                         std::uint8_t end,
                         bool actualStart,
                         bool actualEnd)
    {
        const rack::Vec startVec(
            ::sim_widget::kHp + static_cast<float>(column) * 2.0F * ::sim_widget::kHp,
            static_cast<float>(start) * ::sim_widget::kJackySpace);
        const rack::Vec endVec(
            ::sim_widget::kHp + static_cast<float>(column) * 2.0F * ::sim_widget::kHp,
            static_cast<float>(end) * ::sim_widget::kJackySpace);

        if (start == end) {
            nvgFillColor(context, palette::rgb(palette::segmentRange));
            nvgBeginPath(context);
            nvgCircle(context, startVec.x, startVec.y, 12.0F);
            nvgFill(context);
            return;
        }

        nvgStrokeColor(context, palette::rgb(palette::segmentRail));
        nvgLineCap(context, NVG_ROUND);
        nvgStrokeWidth(context, 20.0F);
        nvgBeginPath(context);
        nvgMoveTo(context, startVec.x, startVec.y);
        nvgLineTo(context, endVec.x, endVec.y);
        nvgStroke(context);

        nvgFillColor(context, palette::rgb(palette::segmentRange));
        if (actualStart) {
            nvgBeginPath(context);
            nvgCircle(context, startVec.x, startVec.y, 10.0F);
            nvgRect(context, startVec.x - 10.0F, startVec.y, 20.0F, 10.0F);
            nvgFill(context);
        }
        if (actualEnd) {
            nvgBeginPath(context);
            nvgCircle(context, endVec.x, endVec.y, 10.0F);
            nvgRect(context, endVec.x - 10.0F, endVec.y - 10.0F, 20.0F, 10.0F);
            nvgFill(context);
        }
    }

    static void drawRange(NVGcontext* context, SegmentState state)
    {
        const auto geometry = helper::segmentRuns(state.marked, state.maximum);
        for (std::size_t index = 0; index < geometry.count; ++index) {
            const auto& run = geometry.runs[index];
            drawLine(context, run.column, run.first, run.last, run.rangeStart, run.rangeEnd);
        }
    }

    static void drawState(NVGcontext* context, SegmentState state, bool drawActive)
    {
        drawRange(context, state);
        if (!drawActive) { return; }

        const auto maximum =
            std::clamp<std::uint8_t>(state.maximum, 1, helper::kMaxSegmentPositions);
        const auto active = static_cast<std::uint8_t>(state.active % maximum);
        const float x =
            ::sim_widget::kHp + static_cast<float>(active / kColumnSize) * 2.0F * ::sim_widget::kHp;
        const float y = static_cast<float>(active % kColumnSize) * ::sim_widget::kJackySpace;
        nvgBeginPath(context);
        nvgCircle(context, x, y, 10.0F);
        nvgFillColor(context, state.activeStyle == SegmentState::ActiveStyle::Alternate
                                  ? palette::rgb(palette::segmentAlternateActive)
                                  : palette::rgb(palette::segmentActive));
        nvgFill(context);
    }

    bool browserPreview_ = false;
    SegmentState state_{};
};

}  // namespace comp
