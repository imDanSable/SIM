#pragma once

#include <algorithm>
#include <cmath>
#include <math.hpp>

namespace mft {

struct OsdLayout {
    using Vec = rack::math::Vec;
    using Rect = rack::math::Rect;

    static constexpr float kGap = 5.F;
    static constexpr float kPad = 7.F;
    static constexpr float kGrip = 6.F;
    static constexpr float kTopBar = 27.F;
    static constexpr float kMinSize = 0.6F;

    struct Frame {
        bool grid;
        bool topBar;
        float head() const
        { return kPad + (grid ? kGrip : 0) + (topBar ? kTopBar : 0); }
        Vec size() const
        { return {2 * kPad, head() + kPad}; }
    };

    float scale = 1.F;
    Rect box;
    Rect topBar, cells;
    int columns = 1;
    int count = 1;

    OsdLayout() = default;
    OsdLayout(Rect box, Frame frame, float scale, int columns, int count)
        : scale(scale), box(box), columns(columns), count(count)
    {
        const float pad = std::round(kPad * scale);
        const float bar = frame.topBar ? std::round(kTopBar * scale) : 0;
        const float head = std::round(frame.head() * scale);
        topBar = {pad, head - bar, box.size.x - 2 * pad, bar};
        cells = {pad, head, box.size.x - 2 * pad, box.size.y - head - pad};
    }

    Rect cell(int index) const
    {
        const float gap = kGap * scale;
        const int line = index / columns;
        const int inLine = std::min(columns, count - line * columns);
        const Vec pitch =
            cells.size.plus({gap, gap}).div(Vec(columns, (count + columns - 1) / columns));
        const Vec at((columns - inLine) / 2.F + index % columns, line);
        const Vec pos = cells.pos.plus(pitch.mult(at));
        return Rect::fromMinMax(pos.round(), pos.plus(pitch).minus({gap, gap}).round());
    }

    Rect grip() const
    { return {box.size.x / 2 - 24, 0, 48, 14}; }

    Rect handle(Vec corner) const
    {
        const Vec size(16, 16);
        return {box.size.minus(size).mult(corner), size};
    }
};

inline rack::math::Rect osdRowArea(rack::math::Rect area, int rows, float bottom)
{
    const float height = (area.size.y - (rows - 1) * OsdLayout::kGap) / rows;
    return {area.pos.x, bottom - height, area.size.x, height};
}

inline OsdLayout osdRow(rack::math::Rect area, int count, float size, bool topBar)
{
    using rack::math::Vec;
    const OsdLayout::Frame frame{.grid = false, .topBar = topBar};
    const Vec preferred(236, 118);
    const Vec readable(148, 74);
    const Vec most = area.size.div(frame.size().plus(preferred));
    const float scale = std::min({std::max(size, OsdLayout::kMinSize), most.x, most.y});
    const Vec around = frame.size().mult(scale);
    const Vec wanted = preferred.mult(scale);
    const float gap = OsdLayout::kGap * scale;
    Vec boxSize;
    int columns = 1;
    float best = 0;
    for (int lines = 1; lines <= count; ++lines) {
        const Vec grid((count + lines - 1) / lines, lines);
        const Vec room = area.size.minus(around).plus({gap, gap}).div(grid).minus({gap, gap});
        const Vec cell = wanted.min(room).floor();
        const Vec legible = cell.div(readable);
        const float score = std::min({1.F, legible.x, legible.y});
        if (score <= best) continue;
        best = score;
        columns = static_cast<int>(grid.x);
        boxSize = cell.plus({gap, gap}).mult(grid).minus({gap, gap}).plus(around);
    }
    boxSize = boxSize.floor();
    const Vec pos(area.pos.x + (area.size.x - boxSize.x) / 2, area.getBottom() - boxSize.y);
    return {{pos.floor(), boxSize}, frame, scale, columns, count};
}

struct OsdGrid {
    using Vec = rack::math::Vec;
    using Rect = rack::math::Rect;

    float size = 1.F;
    Vec place;

    OsdLayout layout(Rect area, bool topBar) const
    {
        const OsdLayout::Frame frame{.grid = true, .topBar = topBar};
        const Vec full = fullSize(frame);
        const Vec most = area.size.div(full);
        const float scale = std::min({std::max(size, OsdLayout::kMinSize), most.x, most.y});
        const Vec boxSize = full.mult(scale).floor();
        const Vec pos = area.pos.plus(area.size.minus(boxSize).mult(place)).round();
        return {{pos, boxSize}, frame, scale, 4, 16};
    }

    OsdGrid moved(Rect area, bool topBar, Vec pos) const
    { return placed(area, {pos, layout(area, topBar).box.size}); }

    OsdGrid resized(Rect area, bool topBar, Vec corner, Vec pointer) const
    {
        const Vec full = fullSize({.grid = true, .topBar = topBar});
        const Rect box = layout(area, topBar).box;
        const Vec away = Vec(1, 1).minus(corner);
        const Vec fixed = box.pos.plus(box.size.mult(away));
        const auto reach = [&](Vec to) {
            return to.minus(fixed).mult(corner.minus(away)).div(full);
        };
        const Vec wanted = reach(pointer);
        const Vec most = reach(area.pos.plus(area.size.mult(corner)));
        OsdGrid result = *this;
        result.size =
            std::max(OsdLayout::kMinSize, std::min({(wanted.x + wanted.y) / 2, most.x, most.y}));
        const Vec boxSize = result.layout(area, topBar).box.size;
        return result.placed(area, {fixed.minus(boxSize.mult(away)), boxSize});
    }

   private:
    static Vec fullSize(OsdLayout::Frame frame)
    {
        constexpr float kGaps = 3 * OsdLayout::kGap;
        return frame.size().plus({4 * 156 + kGaps, 4 * 84 + kGaps});
    }

    OsdGrid placed(Rect area, Rect box) const
    {
        const Vec free = area.size.minus(box.size);
        const Vec share = box.pos.minus(area.pos).div(free);
        const auto keep = [](float free, float share, float kept) {
            return free > 0 ? std::clamp(share, 0.F, 1.F) : kept;
        };
        return {size, {keep(free.x, share.x, place.x), keep(free.y, share.y, place.y)}};
    }
};

}  // namespace mft
