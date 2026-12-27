#include "MftOsdWidget.hpp"

#include "../../comp/Switch.hpp"
#include "MftOsdText.hpp"
#include "TwisterColors.hpp"

namespace {

using Gesture = Mft::Gesture;
using mft::OsdText;

constexpr float kFontHeight = 1.362F;
constexpr float kCapHeight = 0.714F;
constexpr float kPanelRadius = 9.F;

struct Colors {
    NVGcolor ground, cell, empty, text, warning, turn, shift, played;
};

const Colors& colorsFor(bool light)
{
    static const Colors kDark{.ground = nvgRGB(8, 9, 11),
                              .cell = nvgRGB(28, 30, 34),
                              .empty = nvgRGB(17, 19, 23),
                              .text = nvgRGB(255, 255, 255),
                              .warning = nvgRGB(255, 206, 133),
                              .turn = nvgRGB(0, 114, 180),
                              .shift = nvgRGB(176, 79, 0),
                              .played = nvgRGB(141, 249, 196)};
    static const Colors kLight{.ground = nvgRGB(228, 230, 234),
                               .cell = nvgRGB(255, 255, 255),
                               .empty = nvgRGB(214, 217, 223),
                               .text = nvgRGB(20, 21, 24),
                               .warning = nvgRGB(137, 54, 0),
                               .turn = nvgRGB(0, 147, 214),
                               .shift = nvgRGB(219, 114, 0),
                               .played = nvgRGB(0, 115, 84)};
    return light ? kLight : kDark;
}

void fillRect(NVGcontext* vg, Rect box, float radius, NVGcolor color)
{
    nvgBeginPath(vg);
    nvgRoundedRect(vg, RECT_ARGS(box), radius);
    nvgFillColor(vg, color);
    nvgFill(vg);
}

void strokeRect(NVGcontext* vg, Rect box, float radius, NVGcolor color, float width)
{
    const float inset = width / 2;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, RECT_ARGS(box.grow({-inset, -inset})), radius - inset);
    nvgStrokeColor(vg, color);
    nvgStrokeWidth(vg, width);
    nvgStroke(vg);
}

void drawGlyph(NVGcontext* vg, mft::Glyph glyph, NVGcolor ink)
{
    const auto fill = [vg](std::initializer_list<Vec> points) {
        nvgBeginPath(vg);
        nvgMoveTo(vg, points.begin()->x, points.begin()->y);
        for (const auto& point : points)
            nvgLineTo(vg, point.x, point.y);
        nvgClosePath(vg);
        nvgFill(vg);
    };
    nvgFillColor(vg, ink);
    nvgStrokeColor(vg, ink);
    nvgStrokeWidth(vg, 2.8F);
    nvgLineCap(vg, NVG_ROUND);
    nvgBeginPath(vg);
    switch (glyph) {
        case mft::Glyph::Momentary:
            nvgMoveTo(vg, -4.7F, -7);
            nvgLineTo(vg, -4.7F, 2.4F);
            nvgArc(vg, 0, 2.4F, 4.7F, NVG_PI, 0, NVG_CCW);
            nvgLineTo(vg, 4.7F, -2);
            nvgStroke(vg);
            fill({{0.2F, -3}, {9.2F, -3}, {4.7F, -8}});
            break;
        case mft::Glyph::Latched:
            nvgMoveTo(vg, 0, -7.6F);
            nvgLineTo(vg, 0, 3);
            nvgStroke(vg);
            fill({{-5, 3}, {5, 3}, {0, 8}});
            break;
        case mft::Glyph::Shift:
        case mft::Glyph::ShiftLock: {
            const bool lock = glyph == mft::Glyph::ShiftLock;
            const float foot = lock ? 2.75F : 8.F;
            nvgLineCap(vg, NVG_BUTT);
            nvgStrokeWidth(vg, 2.5F);
            nvgArc(vg, 0, 0, 10, nvgDegToRad(194), nvgDegToRad(329.5F), NVG_CW);
            nvgStroke(vg);
            fill({{6.51F, -3.83F}, {10.73F, -6.31F}, {10.39F, -2.05F}});
            fill({{-2.45F, foot},
                  {-2.45F, 1},
                  {-6.15F, 1},
                  {0, -5.1F},
                  {6.15F, 1},
                  {2.45F, 1},
                  {2.45F, foot}});
            if (lock) fill({{-5.5F, 6.15F}, {5.5F, 6.15F}, {5.5F, 9.25F}, {-5.5F, 9.25F}});
            break;
        }
        case mft::Glyph::UnknownPress:
            nvgMoveTo(vg, -4, 0);
            nvgLineTo(vg, 4, 0);
            nvgStroke(vg);
            break;
    }
}

void setTextSize(NVGcontext* vg, float em)
{
    nvgFontSize(vg, em * kFontHeight);
    nvgTextLetterSpacing(vg, -0.015F * em);
}

struct Pen {
    NVGcontext* vg;
    const Colors& colors;
    float scale;
    OsdText text;

    float write(const std::string& words, float x, float y, float em, NVGcolor ink) const
    {
        setTextSize(vg, em);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
        nvgFillColor(vg, ink);
        return nvgText(vg, x, y + em * kCapHeight / 2, words.c_str(), nullptr);
    }

    void symbol(mft::Glyph glyph, float x, float y, float em) const
    {
        nvgSave(vg);
        nvgTranslate(vg, x + em * OsdText::kGlyphWidth / 2, y);
        nvgScale(vg, em / 20, em / 20);
        drawGlyph(vg, glyph, colors.text);
        nvgRestore(vg);
    }

    void drawPanel(Rect box) const
    {
        const float radius = kPanelRadius * scale;
        constexpr float kShadow = 20.F;
        nvgBeginPath(vg);
        nvgRect(vg, RECT_ARGS(box.grow({kShadow, kShadow})));
        nvgRoundedRect(vg, RECT_ARGS(box), radius);
        nvgPathWinding(vg, NVG_HOLE);
        nvgFillPaint(vg,
                     nvgBoxGradient(vg, box.pos.x, box.pos.y + 4, box.size.x, box.size.y, radius,
                                    kShadow, nvgRGBA(0, 0, 0, 130), nvgRGBA(0, 0, 0, 0)));
        nvgFill(vg);
        fillRect(vg, box, radius, colors.ground);
        strokeRect(vg, box, radius, nvgTransRGBAf(colors.text, 0.22F), 1);
    }

    void drawTopBar(Rect bar, int bank) const
    {
        constexpr std::array<std::pair<mft::Glyph, const char*>, 4> kKey{{
            {mft::Glyph::Momentary, "CC hold"},
            {mft::Glyph::Latched, "CC toggle"},
            {mft::Glyph::Shift, "Shift hold"},
            {mft::Glyph::ShiftLock, "Shift toggle"},
        }};
        bar = bar.grow({-4 * scale, 0});
        const float y = bar.getCenter().y - scale;
        const float big = bar.size.y * 0.58F;
        float left = write("MFT ", bar.pos.x, y, big, nvgTransRGBAf(colors.text, 0.7F));
        if (bank >= 0)
            left = write(text.caps("Bank " + std::to_string(bank + 1)), left, y, big, colors.text);
        if (!text.display.showGlyphKey()) return;

        const float em = bar.size.y * 0.44F;
        const float lead = em * (OsdText::kGlyphWidth + OsdText::kSpace);
        const float gap = em;
        float x = bar.getRight() + gap;
        for (const auto& [glyph, name] : kKey)
            x -= lead + text.width(text.caps(name), em) + gap;
        if (x < left + gap) return;
        for (const auto& [glyph, name] : kKey) {
            symbol(glyph, x, y, em);
            x = write(text.caps(name), x + lead, y, em, colors.text) + gap;
        }
    }

    void drawStatus(Rect box, const char* status) const
    {
        const auto words = text.caps(status);
        const float em = 28 * scale;
        const auto middle = box.getCenter();
        write(words, middle.x - text.width(words, em) / 2, middle.y, em, colors.warning);
    }

    void drawBar(Rect box, float value, bool detent, NVGcolor color, bool bare) const
    {
        const float radius = 4 * scale;
        const float origin = detent ? 0.5F : 0.F;
        const float end = origin + value * (1 - origin);
        nvgSave(vg);
        nvgIntersectScissor(vg, box.pos.x + box.size.x * std::min(origin, end), box.pos.y,
                            box.size.x * std::abs(end - origin), box.size.y);
        fillRect(vg, box, radius, color);
        nvgRestore(vg);
        if (bare) strokeRect(vg, box, radius, color, 1);
        if (!detent) return;
        const float x = box.getCenter().x;
        for (const float y : {box.pos.y, box.pos.y + box.size.y * 0.9F})
            fillRect(vg, {x - 1, y, 2, box.size.y * 0.1F}, 0, colors.text);
    }

    void drawLine(const OsdText::Block& block,
                  const OsdText::Line& line,
                  bool symbolized,
                  const std::string& value,
                  Vec middle) const
    {
        const float size = text.size;
        const Vec room = text.room;
        const float number = line.slot > 0 ? text.width(value, size) : 0;
        const float gap = line.name > 0 && line.slot > 0 ? size * block.valueGap() : 0;
        const float total = line.name + gap + number;
        const float shrink = std::min(1.F, room.x / total);
        float left = middle.x - total * shrink / 2;
        float right = left + (line.name + gap) * shrink;
        if (block.bar && gap > 0 && number <= line.slot) {
            const float margin = (room.x - line.name - line.slot) / 4;
            left = middle.x - room.x / 2 + margin;
            right = middle.x + room.x / 2 - margin - (line.slot + number) / 2;
        }
        const float em = size * shrink;
        const auto ink = block.warning ? colors.warning : colors.text;
        if (symbolized) {
            symbol(*block.glyph, left, middle.y, em);
            left += em * (OsdText::kGlyphWidth + OsdText::kSpace);
        }
        write(line.text, left, middle.y, em, ink);
        if (line.slot > 0) write(value, right, middle.y, em, ink);
    }

    void drawBlocks(Rect box, const mft::Cell& cell, const OsdText::Blocks& blocks) const
    {
        const float size = text.size;
        std::vector<std::vector<OsdText::Line>> wrapped;
        float spare = box.size.y + size * OsdText::kBlockGap;
        int bars = 0;
        for (const auto& block : blocks) {
            wrapped.push_back(text.wrap(block));
            spare -= text.height(block, wrapped.back().size()) + size * OsdText::kBlockGap;
            bars += block.bar;
        }
        float y = box.pos.y + (bars ? 0 : spare / 2);
        for (size_t i = 0; i < blocks.size(); ++i) {
            const auto& block = blocks[i];
            const auto& lines = wrapped[i];
            const auto& reading = cell[block.gesture];
            const float tall = text.height(block, lines.size()) + (block.bar ? spare / bars : 0);
            if (block.bar)
                drawBar({box.pos.x, y, box.size.x, tall}, *reading->bar, cell.detent,
                        block.gesture == Gesture::Turn ? colors.turn : colors.shift, lines.empty());
            const auto value = block.value ? mft::displayField(reading->value, text.display.caps,
                                                               text.display.lengths[2]) +
                                                 block.unit
                                           : std::string{};
            Vec middle(box.getCenter().x,
                       y + (tall - size * OsdText::kLineHeight * (lines.size() - 1.F)) / 2);
            for (const auto& line : lines) {
                drawLine(block, line, block.glyph && &line == lines.data(), value, middle);
                middle.y += size * OsdText::kLineHeight;
            }
            y += tall + size * OsdText::kBlockGap;
        }
    }

    float inset() const
    { return std::round(3 * scale); }
    float strip() const
    { return text.display.knobColor ? std::round(5 * scale) : 0; }
    Rect inner(Rect box) const
    {
        return {box.pos.plus({inset(), inset()}),
                box.size.minus({2 * inset(), 2 * inset() + strip()})};
    }

    void drawCell(Rect box,
                  const mft::Cell& cell,
                  const OsdText::Blocks& blocks,
                  bool played,
                  float alpha) const
    {
        const float radius = 6 * scale;
        nvgSave(vg);
        nvgIntersectScissor(vg, RECT_ARGS(box));
        nvgGlobalAlpha(vg, alpha);
        fillRect(vg, box, radius, blocks.empty() ? colors.empty : colors.cell);
        drawBlocks(inner(box), cell, blocks);
        if (played) strokeRect(vg, box, radius, colors.played, std::max(2.F, 3 * scale));
        if (cell.color) {
            const auto rgb = mft::kKnobColors[*cell.color];
            const float w = std::round(box.size.x / 3);
            fillRect(vg, {box.getCenter().x - w / 2, box.getBottom() - strip(), w, 2 * strip()},
                     2 * scale, nvgRGB((rgb >> 8) * 17, ((rgb >> 4) & 15) * 17, (rgb & 15) * 17));
        }
        nvgRestore(vg);
    }
};

}  // namespace

struct MftOsdWidget::Fit {
    std::vector<OsdText::Blocks> cells;
    std::string sample;
    Vec room;
    float size{};
};

struct MftOsdWidget::HandleWidget : widget::OpaqueWidget {
    HandleWidget(MftOsdWidget& osd, std::optional<Vec> corner) : corner(corner), osd_(osd) {}

    const std::optional<Vec> corner;

    void onDragStart(const DragStartEvent&) override
    { grabbed_ = APP->scene->getMousePos().minus(point()); }

    void onDragMove(const DragMoveEvent&) override
    {
        auto& osd = osd_.module_.osd;
        const bool topBar = osd_.module_.display.topBar;
        const mft::OsdGrid grid{osd.size, osd.place};
        const Vec to = APP->scene->getMousePos().minus(grabbed_);
        const auto next =
            corner ? grid.resized(area(), topBar, *corner, to) : grid.moved(area(), topBar, to);
        osd.size = next.size;
        osd.place = next.place;
    }

    void draw(const DrawArgs& args) override
    {
        const auto& colors = colorsFor(osd_.module_.display.light);
        const bool lit =
            APP->event->getHoveredWidget() == this || APP->event->getDraggedWidget() == this;
        nvgIntersectScissor(args.vg, RECT_ARGS(box.zeroPos()));
        strokeRect(args.vg, Rect(box.pos.neg(), osd_.box.size).grow({-2, -2}),
                   kPanelRadius * osd_.layout_.scale - 2,
                   lit ? colors.played : nvgTransRGBAf(colors.text, 0.5F), 2.5F);
    }

   private:
    Vec point() const
    { return osd_.box.pos.plus(osd_.box.size.mult(corner.value_or(Vec()))); }

    MftOsdWidget& osd_;
    Vec grabbed_;
};

MftOsdWidget::MftOsdWidget(Mft& module) : module_(module), fit_(std::make_unique<Fit>())
{
    addChild(new HandleWidget(*this, {}));
    for (const Vec corner : {Vec(0, 0), Vec(1, 0), Vec(0, 1), Vec(1, 1)})
        addChild(new HandleWidget(*this, corner));
}

MftOsdWidget::~MftOsdWidget()
{
    if (parent) parent->removeChild(this);
}

bool MftOsdWidget::isHeld() const
{
    const auto* dragged = APP->event->getDraggedWidget();
    return dragged && dragged->parent == this;
}

math::Rect MftOsdWidget::area()
{
    const auto* scroll = APP->scene->rackScroll;
    Vec size = scroll->box.size;
    if (scroll->verticalScrollbar->visible) size.x -= scroll->verticalScrollbar->box.size.x;
    if (scroll->horizontalScrollbar->visible) size.y -= scroll->horizontalScrollbar->box.size.y;
    return Rect({}, size).grow({-8, -8});
}

math::Rect MftOsdWidget::rowArea() const
{
    const Rect all = area();
    float bottom = all.getBottom();
    int rows = 0;
    bool placed = true;
    for (auto* child : parent->children) {
        if (child == this) placed = false;
        const auto* other = dynamic_cast<MftOsdWidget*>(child);
        if (!other || !other->isRow() || !other->isShown()) continue;
        ++rows;
        if (placed) bottom = other->box.pos.y - mft::OsdLayout::kGap;
    }
    return mft::osdRowArea(all, rows, bottom);
}

void MftOsdWidget::step()
{
    setVisible(isShown());
    if (!visible) return;
    const auto& osd = module_.osd;
    const bool topBar = module_.display.topBar;
    layout_ = isRow() ? mft::osdRow(rowArea(), view.items.size(), osd.size, topBar)
                      : mft::OsdGrid{osd.size, osd.place}.layout(area(), topBar);
    box = layout_.box;
    for (auto* child : children) {
        const auto& corner = static_cast<HandleWidget*>(child)->corner;
        child->box = corner ? layout_.handle(*corner) : layout_.grip();
        child->setVisible(!isRow());
    }
    Widget::step();
}

void MftOsdWidget::draw(const DrawArgs& args)
{
    const auto font = comp::fontSemiBold();
    if (!font) return;
    nvgFontFaceId(args.vg, font->handle);
    const auto& display = module_.display;
    auto* vg = args.vg;
    const auto width = [vg](const std::string& words, float em) {
        setTextSize(vg, em);
        return nvgTextBounds(vg, 0, 0, words.c_str(), nullptr, nullptr);
    };
    Pen pen{vg, colorsFor(display.light), layout_.scale, {display, width, Vec()}};
    pen.drawPanel(box.zeroPos());
    if (display.topBar) pen.drawTopBar(layout_.topBar, view.bank);
    if (view.status) pen.drawStatus(layout_.cells, view.status);

    auto& text = pen.text;
    std::vector<OsdText::Blocks> cells;
    for (const auto& item : view.items)
        cells.push_back(text.blocks(item.cell));
    text.room = pen.inner(layout_.cell(0)).size.minus(Vec(6, 4).mult(layout_.scale));
    if (cells != fit_->cells || text.sample() != fit_->sample || !text.room.equals(fit_->room)) {
        text.fit(cells, isRow());
        *fit_ = {std::move(cells), text.sample(), text.room, text.size};
    }
    text.size = fit_->size;

    const bool playing = !isRow() && std::any_of(view.items.begin(), view.items.end(),
                                                 [](const auto& item) { return item.played; });
    for (size_t i = 0; i < view.items.size(); ++i) {
        const auto& item = view.items[i];
        const bool played = playing && item.played;
        pen.drawCell(layout_.cell(isRow() ? i : item.position), item.cell, fit_->cells[i], played,
                     playing && !played ? 0.76F : 1.F);
    }
    Widget::draw(args);
}
