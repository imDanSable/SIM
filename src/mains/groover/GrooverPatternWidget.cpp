#include "GrooverPatternWidget.hpp"

#include "GrooverScoreWidget.hpp"

#include "GrooverDisplay.hpp"

#include <algorithm>
#include <cmath>
#include <span>

#include "../../comp/Switch.hpp"

namespace groover {
namespace {

constexpr float kDisplaySize = 180.0F;
constexpr float kPastLoop = 0.5F;

constexpr float kInner = kDisplaySize * 0.1625F;
constexpr float kOuter = kDisplaySize * 0.44F;
constexpr float kRing = kInner * 0.84F;
constexpr float kPie = kRing - 2.5F;
constexpr float kPulseGroup = kDisplaySize * 0.475F;
constexpr float kRatchet = kPulseGroup + 4.5F;
constexpr float kEntered = kRatchet + 4.0F;
constexpr float kArcWidth = 2.0F;
constexpr float kBracketCap = 1.5F;
constexpr float kMargin = kEntered + 0.5F - kDisplaySize * 0.5F;
constexpr float kPieCut = 1.6F;
constexpr float kSlotFill = 1.0F;
constexpr float kRankInset = 1.5F;
constexpr float kTick = 3.0F;
constexpr float kRankMark = 2.0F;
constexpr float kPastRank = 0.3F;
constexpr float kCutFill = 0.6F;
constexpr float kSusceptibleCutFill = 0.15F;
constexpr float kSilenced = 0.3F;
constexpr float kHand = 0.8F;
constexpr float kSweep = 0.08F;
constexpr int kSweepSlices = 16;
constexpr float kSweepAlpha = 0.3F;
using Hue = palette::Color;
constexpr palette::ThemedColor kGridInk = palette::mutedOutline;
constexpr palette::ThemedColor kRatchetInk = palette::panelText;
constexpr palette::ThemedColor kRankInk{Hue::cyan, Hue::charcoal, Hue::panelGray};
constexpr palette::ThemedColor kFillInk{Hue::lavender, Hue::mutedGray, Hue::graphite};
constexpr palette::ThemedColor kVelocityInk = palette::mutedOutline;
constexpr palette::ThemedColor kLengthInk = palette::panelText;
constexpr palette::ThemedColor kEnteredInk = palette::lcdCvIndicatorClamped;

constexpr float kTurn = 2.0F * static_cast<float>(M_PI);
constexpr float kTop = -0.25F * kTurn;

constexpr float kBracketGap = (1.6F + 0.5F * kArcWidth) / kPulseGroup;

[[nodiscard]] Vec polar(Vec centre, float r, float a)
{ return centre.plus(Vec(r * std::cos(a), r * std::sin(a))); }
void moveTo(NVGcontext* vg, Vec point)
{ nvgMoveTo(vg, point.x, point.y); }
void lineTo(NVGcontext* vg, Vec point)
{ nvgLineTo(vg, point.x, point.y); }

constexpr float kRowsTop = 13.0F;
constexpr float kCellLabelInset = 2.0F;
constexpr float kCircleInset = 3.0F;
constexpr float kRowsLeft = 10.0F;
constexpr float kTallestRow = 36.0F;
constexpr float kRowInset = 1.0F;

constexpr float kDiagramTop = kRowsTop + 3.0F;
constexpr float kGateSide = 4.0F;
constexpr float kGateHeight = 48.0F;
constexpr float kSlotStroke = 0.6F;
constexpr float kSwingLeft = 29.0F;
constexpr float kSwingGap = 10.0F;
constexpr float kSwingGateGap = 6.0F;
constexpr float kSwingBracketY = kDiagramTop + 23.0F;
constexpr float kSwingGate = 16.0F;
constexpr float kSwingControlsHeight = 21.0F;
constexpr float kSwingBottom = 9.0F;
constexpr float kSwingControlGap = 9.0F;
constexpr float kSwingFooter = kSwingBottom + kSwingControlsHeight + kSwingControlGap;
constexpr float kBranch = 0.75F;
constexpr float kTupletBranch = 1.5F;
constexpr float kLitBranch = 3.0F;

constexpr float kCircle = 0.36F;
constexpr float kRestDot = 0.009F;
constexpr float kLoudGate = 0.02F;
constexpr float kQuietSounding = 0.02F;
constexpr float kLoudSounding = 0.07F;
constexpr float kCross = 0.04F;

[[nodiscard]] float dotRadius(float velocity, float quiet, float loud)
{
    const float share = std::clamp(velocity * 0.1F, 0.0F, 1.0F);
    return std::sqrt(quiet * quiet + share * (loud * loud - quiet * quiet));
}

[[nodiscard]] Vec onCircle(Rect cell, float share)
{ return polar(cell.getCenter(), kCircle * cell.size.x, kTop + share * kTurn); }

struct Hand {
    Vec centre;
    float radius;
    float angle;
};

void drawHands(NVGcontext* vg, std::span<const Hand> hands)
{
    const float step = kSweep * kTurn / static_cast<float>(kSweepSlices);
    nvgSave(vg);
    nvgShapeAntiAlias(vg, 0);
    for (int i = 0; i < kSweepSlices; ++i) {
        const float fade = 1.0F - static_cast<float>(i) / static_cast<float>(kSweepSlices);
        nvgBeginPath(vg);
        for (const Hand& hand : hands) {
            moveTo(vg, hand.centre);
            nvgArc(vg, hand.centre.x, hand.centre.y, hand.radius,
                   hand.angle - static_cast<float>(i + 1) * step,
                   hand.angle - static_cast<float>(i) * step, NVG_CW);
            nvgClosePath(vg);
        }
        nvgFillColor(vg, themed(palette::panelAccent, kSweepAlpha * fade * fade));
        nvgFill(vg);
    }
    nvgRestore(vg);
    nvgBeginPath(vg);
    for (const Hand& hand : hands) {
        moveTo(vg, hand.centre);
        lineTo(vg, polar(hand.centre, hand.radius, hand.angle));
    }
    nvgStrokeColor(vg, themed(palette::panelAccent, kHand));
    nvgStrokeWidth(vg, 1.5F);
    nvgStroke(vg);
}

}  // namespace

struct Plane {
    Vec origin;
    float inner = kInner;
    float outer = kOuter;
    float stroke = 1.0F;
    float beat = 0.0F;

    [[nodiscard]] bool row() const
    { return beat > 0.0F; }
    [[nodiscard]] float at(float time) const
    { return row() ? time * beat : kTop + time * kTurn; }
    [[nodiscard]] float radius(float r) const
    { return row() ? 1.0F : r; }
    [[nodiscard]] Vec point(float r, float a) const
    { return row() ? origin.plus(Vec(a, -r)) : polar(origin, r, a); }
    void along(NVGcontext* vg, float r, float a0, float a1) const
    {
        if (row()) {
            lineTo(vg, point(r, a0));
            lineTo(vg, point(r, a1));
        }
        else {
            nvgArc(vg, origin.x, origin.y, r, a0, a1, a1 < a0 ? NVG_CCW : NVG_CW);
        }
    }
    [[nodiscard]] float height(float velocity) const
    { return inner + std::clamp(velocity * 0.1F, 0.03F, 1.0F) * (outer - inner); }
};

namespace {

void addWedge(NVGcontext* vg, const Plane& plane, float a0, float a1, float r0, float r1)
{
    moveTo(vg, plane.point(r0, plane.at(a0)));
    plane.along(vg, r1, plane.at(a0), plane.at(a1));
    plane.along(vg, r0, plane.at(a1), plane.at(a0));
    nvgClosePath(vg);
}

void addDashedWedge(NVGcontext* vg, const Plane& plane, float a0, float a1, float r0, float r1)
{
    float dash = 0.0F;
    float period = 0.0F;
    float walked = 0.0F;
    Vec last;
    bool started = false;
    bool drawing = false;
    const auto to = [&](Vec point) {
        const Vec d = point.minus(last);
        const float length = d.norm();
        if (started && length > 0.0F) {
            const float s0 = walked;
            const float s1 = walked + length;
            const bool open = drawing;
            drawing = false;
            const auto at = [&](float s) { return last.plus(d.mult((s - s0) / length)); };
            for (auto k = static_cast<int>(std::floor(s0 / period));
                 static_cast<float>(k) * period < s1; ++k) {
                const float on0 = std::max(s0, static_cast<float>(k) * period);
                const float on1 = std::min(s1, static_cast<float>(k) * period + dash);
                if (on1 <= on0) { continue; }
                if (!open || on0 > s0) { moveTo(vg, at(on0)); }
                lineTo(vg, at(on1));
                drawing = on1 == s1;
            }
            walked = s1;
        }
        last = point;
        started = true;
    };
    const auto begin = [&](float length) {
        const float fit = std::min(1.0F, length / 7.0F);
        dash = 2.5F * fit;
        period = dash + 2.0F * fit;
        walked = 0.0F;
        started = false;
        drawing = false;
    };
    for (const float a : {plane.at(a0), plane.at(a1)}) {
        begin(r1 - r0);
        to(plane.point(r0, a));
        to(plane.point(r1, a));
    }
    const float from = plane.at(a0);
    const float until = plane.at(a1);
    for (const float r : {r1, r0}) {
        const float length = std::fabs(until - from) * plane.radius(r);
        begin(length);
        const int steps = std::max(1, static_cast<int>(std::ceil(length)));
        for (int k = 0; k <= steps; ++k) {
            to(plane.point(r, from + (until - from) * static_cast<float>(k) / steps));
        }
    }
}

void addSlice(NVGcontext* vg, Vec centre, int patternBeat, int patternBeats, float r, float cut)
{
    if (patternBeats == 1) {
        nvgCircle(vg, centre.x, centre.y, r);
        return;
    }
    const float share = 1.0F / static_cast<float>(patternBeats);
    const float a0 = kTop + static_cast<float>(patternBeat) * share * kTurn;
    const float a1 = a0 + share * kTurn;
    const float half = 0.5F * cut;
    const float inset = std::asin(std::min(1.0F, half / r));
    moveTo(vg, polar(centre, half / std::sin(0.5F * share * kTurn), 0.5F * (a0 + a1)));
    nvgArc(vg, centre.x, centre.y, r, a0 + inset, a1 - inset, NVG_CW);
    nvgClosePath(vg);
}

[[nodiscard]] const palette::ThemedColor& branchInk(TreeBranch branch)
{
    switch (branch) {
        case TreeBranch::Bar: return palette::panelText;
        case TreeBranch::Group: return kEnteredInk;
        case TreeBranch::Pulses:
        case TreeBranch::Tuplet: return kGroupInk;
        case TreeBranch::Hit: return kRatchetInk;
        default: return kGridInk;
    }
}

void hang(NVGcontext* vg, const Plane& plane)
{
    nvgTranslate(vg, 0.0F, 2.0F * plane.origin.y);
    nvgScale(vg, 1.0F, -1.0F);
}

Rect swingStrip(Rect row)
{ return row.grow(Vec(0.0F, -0.1F * row.size.y)); }

void drawSweep(NVGcontext* vg, Rect area, float share)
{
    const float x = area.pos.x + share * area.size.x;
    const float sweep = kSweep * area.size.x;
    nvgSave(vg);
    nvgIntersectScissor(vg, area.pos.x, area.pos.y, area.size.x, area.size.y);
    nvgBeginPath(vg);
    nvgRect(vg, x - sweep, area.pos.y, sweep, area.size.y);
    nvgFillPaint(vg, nvgLinearGradient(vg, x, 0.0F, x - sweep, 0.0F,
                                       themed(palette::panelAccent, kSweepAlpha),
                                       themed(palette::panelAccent, 0.0F)));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, x, area.pos.y);
    nvgLineTo(vg, x, area.getBottom());
    nvgStrokeColor(vg, themed(palette::panelAccent, kHand));
    nvgStrokeWidth(vg, 1.5F);
    nvgStroke(vg);
    nvgRestore(vg);
}

constexpr float kLegendMargin = 16.0F;

struct GrooverPatternLegendWidget : Widget {
    std::shared_ptr<window::Image> image;

    explicit GrooverPatternLegendWidget(const std::string& figure)
        : image(APP->window->loadImage(asset::plugin(pluginInstance,
                                                     "res/groover/" + figure + "-legend-" +
                                                         std::string(themeName(currentTheme())) +
                                                         ".png")))
    {
        int width = 0;
        int height = 0;
        if (image) { nvgImageSize(APP->window->vg, image->handle, &width, &height); }
        box.size = Vec(width, height).div(2.0F);
        const Vec room = APP->scene->box.size.minus(Vec(kLegendMargin, kLegendMargin));
        if (box.size.x > 0.0F) {
            box.size = box.size.mult(std::min({1.0F, room.x / box.size.x, room.y / box.size.y}));
        }
    }

    void draw(const DrawArgs& args) override
    {
        if (!image) { return; }
        nvgBeginPath(args.vg);
        nvgRect(args.vg, 0.0F, 0.0F, box.size.x, box.size.y);
        nvgFillPaint(args.vg, nvgImagePattern(args.vg, 0.0F, 0.0F, box.size.x, box.size.y, 0.0F,
                                              image->handle, 1.0F));
        nvgFill(args.vg);
    }
};

}  // namespace

struct GrooverPatternWidget::Wedges : rack::widget::Widget {
    GrooverPatternWidget* display = nullptr;
    void draw(const DrawArgs& args) override
    { display->drawPatterns(args.vg); }
};

GrooverPatternWidget::GrooverPatternWidget(Groover* owner, const groover::DisplayFrame& frame)
    : module_(owner), frame_(frame)
{
    box.size = Vec(kDisplaySize + 2.0F * kMargin, kDisplaySize + 2.0F * kMargin);
    for (auto*& cache : caches_) {
        cache = new rack::widget::FramebufferWidget;
        cache->box.size = box.size;
        auto* drawing = new Wedges;
        drawing->display = this;
        drawing->box.size = box.size;
        cache->addChild(drawing);
        addChild(cache);
    }
    parts_ = new rack::widget::Widget;
    parts_->box.size = box.size;
    addChild(parts_);
}

void GrooverPatternWidget::addSwingControls(Widget* bypass, Widget* bypassAll)
{
    const float width = (box.size.x - 2.0F * kGateSide - kSwingControlGap) * 0.5F;
    const float top = box.size.y - kSwingBottom - kSwingControlsHeight;
    bypass->box = Rect(kGateSide, top, width, kSwingControlsHeight);
    bypassAll->box = Rect(box.size.x - kGateSide - width, top, width, kSwingControlsHeight);
    bypass->hide();
    bypassAll->hide();
    addChild(bypass);
    addChild(bypassAll);
}

void GrooverPatternWidget::redraw()
{
    caches_[static_cast<std::size_t>(timeline_.turn.front)]->setDirty();
    for (Widget* part : parts_->children) {
        static_cast<GrooverScoreWidget*>(part)->redraw();
    }
}

void GrooverPatternWidget::draw(const DrawArgs& args)
{
    drawTurn(args, timeline_.turn, caches_);
    parts_->draw(args);
}

void GrooverPatternWidget::follow(const DisplayFrame::Input& shown)
{
    advanceTurn(timeline_.turn, caches_);
    const bool dirty = timeline_.follow(*module_, shown);
    const bool switched = module_->patternView != view_ || module_->multiChannel() != multi_;
    view_ = module_->patternView;
    multi_ = module_->multiChannel();

    const std::size_t count =
        module_->flapOpen && view_ == Groover::PatternView::Score ? cellCount() : 0;
    const bool made = count != parts_->children.size() || (count > 0 && switched);
    if (made) {
        parts_->clearChildren();
        for (std::size_t i = 0; i < count; ++i) {
            const Rect row = rowBox(i);
            parts_->addChild(
                new GrooverScoreWidget(module_, row.pos, row.size, cellFrame(i), true));
        }
    }
    std::size_t row = 0;
    for (Widget* part : parts_->children) {
        static_cast<GrooverScoreWidget*>(part)->follow(made || cellFrame(row++).changed);
    }
    if (switched) { timeline_.turn.mix = 1.0F; }
    if (dirty || made || switched) { redraw(); }
    trees_.resize(view_ == Groover::PatternView::Tree ? cellCount() : 0);
    if (!module_->flapOpen) { return; }
    for (std::size_t i = 0; i < trees_.size(); ++i) {
        const auto& frame = cellFrame(i);
        auto& tree = trees_[i];
        placeTree(frame.playing, tree.layout);
        tree.glow.follow(frame, tree.layout, shows(Feature::EverySlot), shown.seconds);
    }
}

void GrooverPatternWidget::onButton(const ButtonEvent& e)
{
    Widget::onButton(e);
    if (!module_ || e.isConsumed() || e.action != GLFW_PRESS ||
        e.button != GLFW_MOUSE_BUTTON_LEFT || (e.mods & RACK_MOD_MASK) != 0) {
        return;
    }

    pressedCell_ = 0;
    if (multi_) {
        const auto count = timeline_.rows.size();
        pressedCell_ = usesRows(view_, multi_)
                           ? timelineRowAt(e.pos.y - kRowsTop, rowBox(0).size.y, count)
                           : channelAt(gridArea(), count, e.pos);
        if (pressedCell_ < 0) { return; }
        module_->pickLayer(pressedCell_);
    }
    if (rack::settings::lockModules) { e.consume(this); }
}

void GrooverPatternWidget::onDoubleClick(const DoubleClickEvent&)
{
    if (module_ && samePatternCell(previousCell_, pressedCell_)) { module_->toggleChannels(); }
}

void GrooverPatternWidget::step()
{
    if (const auto strikes = frame_.shownStrikes(shows(Feature::Skips)); strikes != struck_) {
        struck_ = strikes;
        redraw();
    }
    Widget::step();
}

void appendLegend(Menu* menu, const Groover* module)
{
    const std::string figure = legendFigure(module);
    menu->addChild(createSubmenuItem("Display legend", "", [figure](Menu* child) {
        child->addChild(new GrooverPatternLegendWidget(figure));
    }));
}

void GrooverPatternWidget::openMenu()
{
    if (module_ == nullptr) { return; }
    const Groover::PatternView view = module_->patternView;
    Menu* menu = createMenu();
    menu->addChild(createMenuLabel("Pattern display"));
    for (const bool shown : {true, false}) {
        menu->addChild(createMenuItem(
            shown ? "All" : "None", "",
            [this, view, shown]() {
                for (const Groover::DisplayFeatureName& name : Groover::kDisplayFeatures) {
                    if (listedIn(view, name.feature, multi_)) {
                        module_->setDisplays(name.feature, shown);
                    }
                }
                redraw();
            },
            false, true));
    }
    menu->addChild(new MenuSeparator);
    for (std::size_t i = 0; i < Groover::kDisplayFeatures.size(); ++i) {
        if (i == Groover::kPatternFeatures) {
            menu->addChild(new MenuSeparator);
            menu->addChild(createMenuLabel("Score"));
        }
        const Groover::DisplayFeatureName& name = Groover::kDisplayFeatures[i];
        if (!listedIn(view, name.feature, multi_)) { continue; }
        menu->addChild(createBoolMenuItem(
            name.label, "", [this, name]() { return module_->displays(name.feature); },
            [this, name](bool shown) {
                module_->setDisplays(name.feature, shown);
                redraw();
            },
            false, true));
    }
    if (view == Groover::PatternView::Score) {
        menu->addChild(new MenuSeparator);
        appendNotation(menu, module_, frame_);
    }
    menu->addChild(new MenuSeparator);
    appendLegend(menu, module_);
}

void GrooverPatternWidget::drawLitPattern(NVGcontext* vg,
                                          const DisplayFrame& frame,
                                          std::size_t i) const
{
    if (hasHangingGates(view_)) {
        const Plane plane = gatePlane();
        drawLitGates(vg, plane, frame);
        if (!shows(Feature::Playhead)) { return; }
        if (view_ == Groover::PatternView::Tree) { drawLitTree(vg, frame.playing, trees_[i]); }
        else if (frame.patternBeat >= 0) {
            drawSweep(vg,
                      Rect(plane.origin.x, kDiagramTop, plane.beat,
                           plane.origin.y + plane.outer - kDiagramTop),
                      frame.hand);
            const float x = plane.origin.x + plane.at(frame.hand);
            nvgBeginPath(vg);
            nvgMoveTo(vg, x - kTick, kDiagramTop);
            nvgLineTo(vg, x + kTick, kDiagramTop);
            nvgLineTo(vg, x, kDiagramTop + kTick);
            nvgFillColor(vg, themed(palette::panelAccent));
            nvgFill(vg);
        }
        return;
    }
    if (frame.patternBeat < 0) { return; }
    const Vec c = centre();
    drawLitGates(vg, Plane{.origin = c}, frame);
    nvgBeginPath(vg);
    addSlice(vg, c, frame.patternBeat, frame.playing.params.bars * frame.playing.params.beats, kPie,
             kPieCut);
    nvgFillColor(vg, themed(palette::panelAccent, kPlayedBeat));
    nvgFill(vg);
}

Vec GrooverPatternWidget::centre() const
{ return box.size.div(2.0F); }

Plane GrooverPatternWidget::gatePlane() const
{
    const bool swing = view_ == Groover::PatternView::Swing;
    const float left = swing ? kSwingLeft : kGateSide;
    const float height = swing ? kSwingGate : kGateHeight;
    const float bottom = box.size.y - (swing ? kSwingFooter : kGateSide);
    return {.origin = Vec(left, bottom - height),
            .inner = 0.0F,
            .outer = height,
            .stroke = kSlotStroke,
            .beat = box.size.x - left - kGateSide};
}

void GrooverPatternWidget::placeTree(const Built& built, TreeLayout& out) const
{
    const Plane plane = gatePlane();
    layOutTree(built, shows(Feature::Spread), shows(Feature::Silenced),
               Rect(plane.origin.x, kDiagramTop, plane.beat, plane.origin.y - kDiagramTop), out);
}

std::vector<SlotTurn> GrooverPatternWidget::drawnSlots(const DisplayFrame& frame) const
{
    const Built& built = frame.drawn();
    const groover::Pattern& pattern = built.pattern;
    const auto bounds = frame.nextLoop.bounds();
    std::vector<SlotTurn> slots;
    for (int slot = 0; slot < pattern.count; ++slot) {
        const auto j = static_cast<std::size_t>(slot);
        slots.push_back({pattern.start[j], pattern.end[j], plainEnd(built.params, pattern, j), slot,
                         frame.struckSlot(slot), !bounds.contains(pattern.start[j])});
    }
    return slots;
}

bool GrooverPatternWidget::shows(Feature feature) const
{ return module_ == nullptr || module_->displays(feature); }

Rect GrooverPatternWidget::rowBox(std::size_t i) const
{
    const float height = box.size.y - kRowsTop;
    if (!multi_) { return {0.0F, kRowsTop, box.size.x, height}; }
    const float pitch =
        std::min(kTallestRow, height / static_cast<float>(std::max<std::size_t>(cellCount(), 1)));
    return {kRowsLeft, kRowsTop + static_cast<float>(i) * pitch, box.size.x - kRowsLeft, pitch};
}

Rect GrooverPatternWidget::rowArea() const
{
    Rect area = rowBox(0);
    area.size.y *= static_cast<float>(cellCount());
    return area;
}

Plane GrooverPatternWidget::rowPlane(std::size_t i) const
{
    const Rect row = rowBox(i);
    return {.origin = Vec(row.getLeft(), row.getBottom() - kRowInset),
            .inner = 0.0F,
            .outer = row.size.y - 2.0F * kRowInset,
            .stroke = kSlotStroke,
            .beat = row.size.x / static_cast<float>(kPageBeats)};
}

Rect GrooverPatternWidget::gridArea() const
{ return {0.0F, kRowsTop, box.size.x, box.size.y - kRowsTop}; }

void GrooverPatternWidget::drawChannel(NVGcontext* vg,
                                       std::size_t channel,
                                       Rect band,
                                       Vec label,
                                       int align) const
{
    const bool shown = static_cast<int>(channel) == frame_.channel;
    if (shown) {
        nvgBeginPath(vg);
        nvgRect(vg, band.pos.x, band.pos.y, band.size.x, band.size.y);
        nvgFillColor(vg, themed(kGridInk, 0.2F));
        nvgFill(vg);
    }
    nvgSave(vg);
    nvgGlobalAlpha(vg, shown ? 1.0F : 0.6F);
    comp::drawSwitchLabel(vg, std::to_string(channel + 1), label.x, label.y, align, {}, 2.0F);
    nvgRestore(vg);
}

std::size_t GrooverPatternWidget::cellCount() const
{ return multi_ ? timeline_.rows.size() : 1; }

const DisplayFrame& GrooverPatternWidget::cellFrame(std::size_t i) const
{ return multi_ ? timeline_.rows[i].frame : frame_; }

template <typename Draw>
void GrooverPatternWidget::drawCells(NVGcontext* vg, Draw draw) const
{
    const auto cells = cellCount();
    for (std::size_t i = 0; i < cells; ++i) {
        const auto& frame = cellFrame(i);
        if (module_ != nullptr && !frame.shown) { continue; }
        const Rect cell = multi_ ? channelCell(gridArea(), cells, i) : Rect(Vec(), box.size);
        nvgSave(vg);
        draw(frame, cell, i);
        nvgRestore(vg);
    }
}

float GrooverPatternWidget::fitCell(NVGcontext* vg, Rect cell) const
{
    if (!multi_) { return 1.0F; }
    if (view_ == Groover::PatternView::Circular) {
        cell = cell.grow(Vec(-kCircleInset, -kCircleInset));
    }
    const float scale = cell.size.x / box.size.x;
    nvgTranslate(vg, cell.pos.x, cell.pos.y);
    nvgScale(vg, scale, scale);
    return scale;
}

void GrooverPatternWidget::drawPatterns(NVGcontext* vg) const
{
    if (usesRows(view_, multi_)) { return drawRows(vg); }
    drawCells(vg, [&](const DisplayFrame& frame, Rect cell, std::size_t i) {
        if (multi_) {
            drawChannel(vg, i, cell, cell.pos.plus(Vec(kCellLabelInset, kCellLabelInset)),
                        NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
        }
        if (view_ == Groover::PatternView::Polygon) { return drawPolygon(vg, frame, cell); }
        fitCell(vg, cell);
        drawPattern(vg, frame);
    });
}

void GrooverPatternWidget::drawLayer(const DrawArgs& args, int layer)
{
    Widget::drawLayer(args, layer);
    if (layer != 1) { return; }
    NVGcontext* vg = args.vg;
    if (usesRows(view_, multi_)) { return drawLitRows(vg); }

    const bool polygon = view_ == Groover::PatternView::Polygon;
    const bool handsShown = !hasHangingGates(view_) && shows(Feature::Playhead);
    std::array<Hand, Groover::kMaxVoices> hands{};
    std::size_t used = 0;
    drawCells(vg, [&](const DisplayFrame& frame, Rect cell, std::size_t i) {
        float radius;
        if (polygon) {
            radius = kCircle * cell.size.x;
            drawLitPolygon(vg, frame, cell);
        }
        else {
            radius = kPulseGroup * fitCell(vg, cell);
            drawLitPattern(vg, frame, i);
        }
        if (handsShown && frame.patternBeat >= 0) {
            hands[used++] = {cell.getCenter(), radius, kTop + frame.hand * kTurn};
        }
    });
    if (used > 0) { drawHands(vg, std::span(hands.data(), used)); }
}

void GrooverPatternWidget::drawPolygon(NVGcontext* vg, const DisplayFrame& frame, Rect cell) const
{
    const Pattern& pattern = frame.drawn().pattern;
    const Vec c = cell.getCenter();
    const float cross = kCross * cell.size.x;
    const auto at = [&](int slot) {
        return onCircle(cell, pattern.start[static_cast<std::size_t>(slot)]);
    };
    nvgBeginPath(vg);
    nvgCircle(vg, c.x, c.y, kCircle * cell.size.x);
    nvgStrokeColor(vg, themed(kGridInk, 0.45F));
    nvgStrokeWidth(vg, 0.7F);
    nvgStroke(vg);
    nvgStrokeWidth(vg, 1.0F);
    nvgStrokeColor(vg, themed(kGroupInk));
    nvgBeginPath(vg);
    bool first = true;
    for (int slot = 0; slot < pattern.count; ++slot) {
        if (!pattern.on[static_cast<std::size_t>(slot)]) { continue; }
        (first ? moveTo : lineTo)(vg, at(slot));
        first = false;
    }
    nvgClosePath(vg);
    nvgFillColor(vg, themed(kFillInk, 0.25F));
    nvgFill(vg);
    nvgStroke(vg);
    for (const bool on : {true, false}) {
        if (!on && !shows(Feature::Silenced)) { continue; }
        nvgBeginPath(vg);
        for (int slot = 0; slot < pattern.count; ++slot) {
            const auto j = static_cast<std::size_t>(slot);
            if (pattern.on[j] != on) { continue; }
            const Vec p = at(slot);
            const float r = on ? dotRadius(pattern.velocity[j], kRestDot, kLoudGate) : kRestDot;
            nvgCircle(vg, p.x, p.y, r * cell.size.x);
        }
        if (on) {
            nvgStrokeColor(vg, themed(palette::panelText));
            nvgStroke(vg);
        }
        else {
            nvgFillColor(vg, themed(kGridInk));
            nvgFill(vg);
        }
    }
    if (!shows(Feature::Skips)) { return; }
    nvgStrokeColor(vg, themed(palette::panelText));
    nvgBeginPath(vg);
    for (int slot = 0; slot < pattern.count; ++slot) {
        if (!pattern.on[static_cast<std::size_t>(slot)] || !frame.struckSlot(slot)) { continue; }
        for (const float side : {-1.0F, 1.0F}) {
            moveTo(vg, at(slot).plus(Vec(-cross, -side * cross)));
            lineTo(vg, at(slot).plus(Vec(cross, side * cross)));
        }
    }
    nvgStroke(vg);
}

void GrooverPatternWidget::drawLitPolygon(NVGcontext* vg,
                                          const DisplayFrame& frame,
                                          Rect cell) const
{
    const Pattern& playing = frame.playing.pattern;
    for (const int slot : frame.lit) {
        const auto j = static_cast<std::size_t>(slot);
        const Vec p = onCircle(cell, playing.start[j]);
        nvgBeginPath(vg);
        nvgCircle(vg, p.x, p.y,
                  dotRadius(playing.velocity[j], kQuietSounding, kLoudSounding) * cell.size.x);
        nvgFillColor(vg, themed(palette::panelAccent, frame.glow.level[j]));
        nvgFill(vg);
    }
}

void GrooverPatternWidget::drawRows(NVGcontext* vg) const
{
    for (std::size_t i = 0; multi_ && i < cellCount(); ++i) {
        const Rect row = rowBox(i);
        drawChannel(vg, i, Rect(0.0F, row.pos.y, box.size.x, row.size.y),
                    Vec(row.pos.x - kCellLabelInset, row.getCenter().y),
                    NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
        if (view_ == Groover::PatternView::Swing) {
            drawSwingSlots(vg, swingStrip(row), cellFrame(i));
        }
    }
    if (view_ != Groover::PatternView::Timeline) { return; }
    const Rect area = rowArea();
    const auto stroke = [vg](const palette::ThemedColor& color, float alpha, float width) {
        nvgStrokeColor(vg, themed(color, alpha));
        nvgStrokeWidth(vg, width);
        nvgStroke(vg);
    };
    nvgSave(vg);
    nvgIntersectScissor(vg, area.pos.x, area.pos.y, area.size.x, area.size.y);
    nvgBeginPath(vg);
    const Plane first = rowPlane(0);
    for (int beat = 0; beat <= kPageBeats; ++beat) {
        const float x = first.point(0.0F, first.at(static_cast<float>(beat))).x;
        nvgMoveTo(vg, x, area.getTop());
        nvgLineTo(vg, x, area.getBottom());
    }
    stroke(kGridInk, 0.22F, 0.7F);
    for (std::size_t i = 0; i < timeline_.rows.size(); ++i) {
        const TimelineRow& row = timeline_.rows[i];
        const Plane plane = rowPlane(i);
        const auto starts = [&](const auto& marked, const palette::ThemedColor& color,
                                float alpha) {
            nvgBeginPath(vg);
            for (const TimelineRow::Beat& beat : row.beats) {
                if (!marked(beat)) { continue; }
                moveTo(vg, plane.point(plane.inner, plane.at(beat.start)));
                lineTo(vg, plane.point(plane.outer, plane.at(beat.start)));
            }
            stroke(color, alpha, 1.2F);
        };
        starts([&row](const TimelineRow::Beat& beat) { return row.startsBar(beat); }, kGridInk,
               1.0F);
        const Params& params = row.frame.drawn().params;
        if (shows(Feature::BaseVelocity) && params.velocityDepth != 0.0F) {
            const float r = plane.height(params.baseVelocity);
            nvgBeginPath(vg);
            for (const TimelineRow::Beat& beat : row.beats) {
                moveTo(vg, plane.point(r, plane.at(beat.start)));
                lineTo(vg, plane.point(r, plane.at(beat.end)));
            }
            stroke(kVelocityInk, 0.3F, 0.7F);
        }
        drawSlots(vg, plane, row.frame, row.slots);
        if (shows(Feature::LengthRing)) {
            starts([](const TimelineRow::Beat& beat) { return beat.loopBeat == 0; }, kLengthInk,
                   0.9F);
        }
    }
    nvgRestore(vg);
}

void GrooverPatternWidget::drawLitRows(NVGcontext* vg) const
{
    if (view_ == Groover::PatternView::Score) { return; }
    if (view_ == Groover::PatternView::Swing) {
        if (!shows(Feature::Playhead)) { return; }
        for (std::size_t i = 0; i < cellCount(); ++i) {
            const auto& frame = cellFrame(i);
            if (frame.patternBeat >= 0) { drawSweep(vg, swingStrip(rowBox(i)), frame.hand); }
        }
        return;
    }
    const Rect area = rowArea();
    nvgSave(vg);
    nvgIntersectScissor(vg, area.pos.x, area.pos.y, area.size.x, area.size.y);
    for (std::size_t i = 0; i < timeline_.rows.size(); ++i) {
        const TimelineRow& row = timeline_.rows[i];
        const Plane plane = rowPlane(i);
        for (const int turn : row.lit) {
            const SlotTurn& gate = row.playing[static_cast<std::size_t>(turn)];
            const auto j = static_cast<std::size_t>(gate.slot);
            const float level = turn == row.sounding ? 1.0F : row.frame.glow.level[j];
            nvgBeginPath(vg);
            addWedge(vg, plane, gate.start, gate.end, plane.inner,
                     plane.height(row.frame.playing.pattern.velocity[j]));
            nvgFillColor(vg, themed(palette::panelAccent, level * timeline_.turn.mix));
            nvgFill(vg);
        }
    }
    nvgRestore(vg);
    if (timeline_.hand >= 0.0F && shows(Feature::Playhead)) {
        drawSweep(vg, area, timeline_.hand / static_cast<float>(kPageBeats));
    }
}

void GrooverPatternWidget::drawPattern(NVGcontext* vg, const DisplayFrame& frame) const
{
    if (hasHangingGates(view_)) {
        if (frame.drawn().pattern.count == 0) { return; }
        const Plane plane = gatePlane();
        if (view_ == Groover::PatternView::Swing) { return drawSwing(vg, plane, frame); }
        drawTree(vg, frame.drawn());
        nvgSave(vg);
        hang(vg, plane);
        drawSlots(vg, plane, frame, drawnSlots(frame));
        nvgRestore(vg);
        return;
    }
    const Vec c = centre();
    const auto drawLoopRange = [&]() {
        if (!shows(Feature::LengthRing)) { return; }
        const float from = kTop + frame.nextLoop.startShare() * kTurn;
        const float to = from + frame.nextLoop.lengthShare() * kTurn;
        nvgBeginPath(vg);
        nvgArc(vg, c.x, c.y, kRing, from, to, NVG_CW);
        nvgStrokeColor(vg, themed(kLengthInk, 0.9F));
        nvgStrokeWidth(vg, kArcWidth);
        nvgStroke(vg);
        nvgBeginPath(vg);
        for (const float a : {from, to}) {
            moveTo(vg, polar(c, kRing, a));
            lineTo(vg, c);
        }
        nvgStrokeWidth(vg, 1.0F);
        nvgStroke(vg);
    };
    const Built& built = frame.drawn();
    const groover::Pattern& pattern = built.pattern;
    if (pattern.count == 0) {
        drawLoopRange();
        return;
    }
    drawGrid(vg, built.params);
    drawSlots(vg, Plane{.origin = c}, frame, drawnSlots(frame));
    drawStructure(vg, built);
    drawLoopRange();
}

void GrooverPatternWidget::drawSlots(NVGcontext* vg,
                                     const Plane& plane,
                                     const DisplayFrame& frame,
                                     const std::vector<SlotTurn>& slots) const
{
    const bool ranks = shows(Feature::Rank);
    const bool spreads = shows(Feature::Spread);
    const auto outlined = [spreads](const SlotTurn& turn) {
        return spreads ? turn.plain : turn.end;
    };
    const Built& built = frame.drawn();
    const Pattern& pattern = built.pattern;
    for (const SlotTurn& turn : slots) {
        const auto j = static_cast<std::size_t>(turn.slot);
        if (!pattern.on[j]) { continue; }
        const float start = turn.start;
        const float end = turn.end;
        const float plain = outlined(turn);
        const float r0 = plane.inner;
        const float r1 = plane.height(pattern.velocity[j]);
        const float inset = std::min(kRankInset, 0.5F * (r1 - r0));
        const float rank = ranks ? r0 + inset + built.marks.rank[j] * (r1 - r0 - 2.0F * inset) : r1;
        const float playProbability =
            shows(Feature::PlayProbability) ? pattern.playProbability[j] : 1.0F;
        const float alpha =
            (turn.unplayed ? kPastLoop * kSlotFill : kSlotFill) * playProbability * playProbability;
        const auto fill = [&](const auto& add, float a) {
            const auto band = [&](float from, float to, float b) {
                nvgBeginPath(vg);
                add(from, to);
                nvgFillColor(vg, themed(kFillInk, b));
                nvgFill(vg);
            };
            band(r0, rank, a);
            if (rank < r1) { band(rank, r1, a * kPastRank); }
        };
        fill([&](float from, float to) { addWedge(vg, plane, start, end, from, to); }, alpha);
        if (spreads && built.params.durationSpread != 0.0F) {
            const float susceptible =
                spreadCut(pattern.start[j], pattern.end[j], plainEnd(built.params, pattern, j),
                          built.params.durationSpread);
            fill([&](float from, float to) { addWedge(vg, plane, end, plain, from, to); },
                 alpha * (kCutFill + (kSusceptibleCutFill - kCutFill) * susceptible));
        }
        if (ranks) {
            const float mid = plane.at((start + plain) * 0.5F);
            const float half = std::max(kRankMark / plane.radius(rank),
                                        0.5F * (plane.at(plain) - plane.at(start)));
            nvgBeginPath(vg);
            moveTo(vg, plane.point(rank, mid - half));
            plane.along(vg, rank, mid - half, mid + half);
            nvgStrokeColor(vg, themed(kRankInk, 0.8F));
            nvgStrokeWidth(vg, plane.stroke);
            nvgStroke(vg);
        }
    }
    nvgStrokeWidth(vg, plane.stroke);
    for (const bool on : {true, false}) {
        if (!on && !shows(Feature::Silenced)) { continue; }
        for (const bool unplayed : {false, true}) {
            nvgBeginPath(vg);
            for (const SlotTurn& turn : slots) {
                const auto j = static_cast<std::size_t>(turn.slot);
                if (pattern.on[j] != on || turn.unplayed != unplayed) { continue; }
                const auto add =
                    on && turn.struck && shows(Feature::Skips) ? addDashedWedge : addWedge;
                const float r1 = plane.height(pattern.velocity[j]);
                add(vg, plane, turn.start, outlined(turn), plane.inner, r1);
                if (!plane.row()) {
                    moveTo(vg, plane.point(r1, plane.at(turn.start)));
                    lineTo(vg, plane.point(r1 + kTick, plane.at(turn.start)));
                }
            }
            const float alpha = (on ? 1.0F : kSilenced) * (unplayed ? kPastLoop : 1.0F);
            nvgStrokeColor(vg, themed(palette::panelAccent, alpha));
            nvgStroke(vg);
        }
    }
}

void GrooverPatternWidget::drawGrid(NVGcontext* vg, const groover::Params& params) const
{
    const NVGcolor ink = themed(kGridInk);
    const Vec c = centre();
    const int patternBeats = params.bars * params.beats;
    const float r = kPie;
    const auto angle = [patternBeats](int patternBeat) {
        return kTop + static_cast<float>(patternBeat) / static_cast<float>(patternBeats) * kTurn;
    };
    for (const bool bar : {false, true}) {
        nvgBeginPath(vg);
        for (int patternBeat = 0; patternBeat < patternBeats; ++patternBeat) {
            if ((patternBeat % params.beats == 0) != bar) { continue; }
            nvgMoveTo(vg, c.x, c.y);
            nvgArc(vg, c.x, c.y, r, angle(patternBeat), angle(patternBeat + 1), NVG_CW);
            nvgClosePath(vg);
        }
        nvgFillColor(vg, nvgTransRGBAf(ink, bar ? 0.4F : 0.22F));
        nvgFill(vg);
    }
    if (patternBeats > 1) {
        nvgGlobalCompositeOperation(vg, NVG_DESTINATION_OUT);
        nvgBeginPath(vg);
        for (int patternBeat = 0; patternBeat < patternBeats; ++patternBeat) {
            nvgMoveTo(vg, c.x, c.y);
            lineTo(vg, polar(c, r, angle(patternBeat)));
        }
        nvgStrokeColor(vg, nvgRGBAf(0.0F, 0.0F, 0.0F, 1.0F));
        nvgStrokeWidth(vg, kPieCut);
        nvgStroke(vg);
        nvgGlobalCompositeOperation(vg, NVG_SOURCE_OVER);
    }
    nvgBeginPath(vg);
    if (patternBeats == 1) { nvgCircle(vg, c.x, c.y, r); }
    for (int patternBeat = 0; patternBeats > 1 && patternBeat < patternBeats; ++patternBeat) {
        nvgMoveTo(vg, c.x, c.y);
        nvgArc(vg, c.x, c.y, r, angle(patternBeat), angle(patternBeat + 1), NVG_CW);
        nvgClosePath(vg);
    }
    nvgStrokeColor(vg, themed(palette::lightOutline));
    nvgStrokeWidth(vg, 0.75F);
    nvgStroke(vg);
    if (params.velocityDepth != 0.0F && shows(Feature::BaseVelocity)) {
        nvgBeginPath(vg);
        nvgCircle(vg, c.x, c.y, Plane{}.height(params.baseVelocity));
        nvgStrokeColor(vg, themed(kVelocityInk, 0.3F));
        nvgStrokeWidth(vg, 1.0F);
        nvgStroke(vg);
    }
}

void GrooverPatternWidget::drawStructure(NVGcontext* vg, const Built& built) const
{
    const Vec c = centre();
    const groover::Marks& marks = built.marks;
    const auto stroke = [vg, c](const auto& arcs, int count, float r, float width,
                                const palette::ThemedColor& color, float alpha, float cap = 0.0F) {
        if (count == 0) { return; }
        nvgBeginPath(vg);
        for (int i = 0; i < count; ++i) {
            const groover::Arc& arc = arcs[static_cast<std::size_t>(i)];
            const float gap = bracketGap((arc.to - arc.from) * kTurn, kBracketGap);
            const float a0 = kTop + arc.from * kTurn + gap;
            const float a1 = kTop + arc.to * kTurn - gap;
            moveTo(vg, polar(c, r, a0));
            nvgArc(vg, c.x, c.y, r, a0, a1, NVG_CW);
            if (cap > 0.0F) {
                for (const float a : {a0, a1}) {
                    moveTo(vg, polar(c, r - cap, a));
                    lineTo(vg, polar(c, r + cap, a));
                }
            }
        }
        nvgStrokeColor(vg, themed(color, alpha));
        nvgStrokeWidth(vg, width);
        nvgStroke(vg);
    };
    if (shows(Feature::Ratchets)) {
        stroke(marks.ratchets, marks.ratchetCount, kRatchet, kArcWidth, kRatchetInk, 1.0F,
               kBracketCap);
    }
    if (marks.pulseGroupCount > 1 && shows(Feature::PulseGroups)) {
        stroke(marks.pulseGroups, marks.pulseGroupCount, kPulseGroup, 1.0F, kGroupInk, 0.7F,
               kBracketCap);
    }
    if (shows(Feature::Tuplets)) {
        stroke(marks.tuplets, marks.tupletCount, kPulseGroup, kArcWidth, kGroupInk, 1.0F,
               kBracketCap);
    }
    if (!shows(Feature::Groups)) { return; }
    std::array<groover::Arc, groover::kMaxScoreGroups> entered;
    int count = 0;
    const groover::Params& p = built.params;
    const auto pulses = static_cast<float>(p.bars * p.beats * p.rate);
    groover::forEachGroup(p, [&](int first, int size) {
        entered[static_cast<std::size_t>(count++)] = {static_cast<float>(first) / pulses,
                                                      static_cast<float>(first + size) / pulses};
    });
    stroke(entered, count, kEntered, 1.0F, kEnteredInk, 0.6F);
}

void GrooverPatternWidget::drawSwing(NVGcontext* vg,
                                     const Plane& plane,
                                     const DisplayFrame& frame) const
{
    const Built& built = frame.drawn();
    const auto x = [&](float share) { return plane.origin.x + plane.at(share); };
    const int beats = built.params.beats * built.params.bars;
    const float width = plane.beat / static_cast<float>(beats);
    const float straightGates = kSwingBracketY + 12.0F;
    const float gateBottom = plane.origin.y + kSwingGate;
    const float slotMiddle = (straightGates + gateBottom) * 0.5F;
    const float slotTop = straightGates + kSwingGate + kSwingGateGap;
    const float slotBottom = plane.origin.y - kSwingGateGap;
    const auto label = [&](const char* text, float y) {
        comp::drawSwitchLabel(vg, text, kGateSide, y, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, {}, 2.0F);
    };
    label("Beats", kDiagramTop + 6.0F);
    label("Gates", straightGates + kSwingGate * 0.5F);
    label("Slots", slotMiddle);
    label("Gates", gateBottom - kSwingGate * 0.5F);
    nvgBeginPath(vg);
    for (int beat = 0; beat < beats; beat += 2) {
        nvgRect(vg, plane.origin.x + static_cast<float>(beat) * width, kDiagramTop, width,
                kSwingBracketY - kDiagramTop);
    }
    nvgFillColor(vg, themed(kGridInk, 0.15F));
    nvgFill(vg);
    nvgBeginPath(vg);
    for (int beat = 0; beat <= beats; ++beat) {
        const float left = plane.origin.x + static_cast<float>(beat) * width;
        nvgMoveTo(vg, left, kDiagramTop + 12.0F);
        nvgLineTo(vg, left, gateBottom);
        if (beat < beats && width >= 12.0F) {
            comp::drawSwitchLabel(vg, std::to_string(beat + 1), left + width * 0.5F,
                                  kDiagramTop + 6.0F, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, {},
                                  2.0F);
        }
    }
    nvgStrokeColor(vg, themed(kGridInk, 0.22F));
    nvgStrokeWidth(vg, 0.7F);
    nvgStroke(vg);
    if (shows(Feature::PulseGroups)) {
        nvgBeginPath(vg);
        for (int i = 0; i < built.marks.pulseGroupCount; ++i) {
            const Arc group = built.marks.pulseGroups[static_cast<std::size_t>(i)];
            const float inset = std::min(1.5F, plane.at(group.to - group.from) * 0.2F);
            const float left = x(group.from) + inset;
            const float right = x(group.to) - inset;
            if (right - left >= 10.0F) {
                const auto node = built.tree.pulseGroups[i];
                comp::drawSwitchLabel(vg, std::to_string(built.tree.nodes[node].childCount),
                                      (left + right) * 0.5F, kSwingBracketY - 5.0F,
                                      NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, {}, 2.0F);
            }
            nvgMoveTo(vg, left, kSwingBracketY + 5.0F);
            nvgLineTo(vg, left, kSwingBracketY);
            nvgLineTo(vg, right, kSwingBracketY);
            nvgLineTo(vg, right, kSwingBracketY + 5.0F);
        }
        nvgStrokeColor(vg, themed(kGroupInk));
        nvgStrokeWidth(vg, 1.0F);
        nvgStroke(vg);
    }
    drawSwingSlots(vg, Rect(plane.origin.x, slotTop, plane.beat, slotBottom - slotTop), frame);
}

void GrooverPatternWidget::drawSwingSlots(NVGcontext* vg,
                                          Rect area,
                                          const DisplayFrame& frame) const
{
    const Built& built = frame.drawn();
    const auto width = [&](float share) { return area.size.x * share; };
    const auto x = [&](float share) { return area.pos.x + width(share); };
    const float slotTop = area.getTop();
    const float slotBottom = area.getBottom();
    const float halfGap = multi_ ? area.size.y * 0.25F : kSwingGap * 0.5F;
    const float gapTop = area.getCenter().y - halfGap;
    const float gapBottom = area.getCenter().y + halfGap;
    const auto bounds = frame.nextLoop.bounds();
    const Pattern& pattern = built.pattern;
    const bool rests = shows(Feature::Silenced);
    forEachOnset(built, [&](std::size_t slot, float straight, float start, float span) {
        const bool on = pattern.on[slot];
        if (!on && !rests) { return; }
        const float alpha = (on ? 1.0F : kSilenced) * (bounds.contains(start) ? 1.0F : kPastLoop);
        const float swung = slotWidth(pattern, slot);
        nvgBeginPath(vg);
        nvgRect(vg, x(straight), slotTop, width(span), gapTop - slotTop);
        nvgRect(vg, x(start), gapBottom, width(swung), slotBottom - gapBottom);
        nvgFillColor(vg, themed(kGridInk, (slot % 2 == 0 ? 0.15F : 0.32F) * alpha));
        nvgFill(vg);
        nvgStrokeColor(vg, themed(kGridInk, 0.6F * alpha));
        nvgStrokeWidth(vg, kSlotStroke);
        nvgStroke(vg);
        if (straight != start) {
            nvgBeginPath(vg);
            nvgMoveTo(vg, x(straight), gapTop);
            nvgLineTo(vg, x(start), gapBottom);
            nvgStrokeColor(vg, themed(palette::panelAccent, alpha));
            nvgStrokeWidth(vg, 1.25F);
            nvgStroke(vg);
        }
        if (multi_) { return; }
        const float gate = pattern.end[slot] - start;
        nvgBeginPath(vg);
        nvgRect(vg, x(straight), slotTop - kSwingGateGap - kSwingGate,
                width(straightGateWidth(gate, swung, span)), kSwingGate);
        nvgRect(vg, x(start), slotBottom + kSwingGateGap, width(gate), kSwingGate);
        if (on) {
            nvgFillColor(vg, themed(kFillInk, alpha));
            nvgFill(vg);
        }
        else {
            nvgStrokeColor(vg, themed(palette::panelAccent, alpha));
            nvgStrokeWidth(vg, kSlotStroke);
            nvgStroke(vg);
        }
    });
}

void GrooverPatternWidget::drawTree(NVGcontext* vg, const Built& built) const
{
    TreeLayout layout;
    placeTree(built, layout);
    nvgLineCap(vg, NVG_ROUND);
    for (int n = 1; n < built.treePoints(); ++n) {
        const TreePoint& point = layout[static_cast<std::size_t>(n)];
        if (point.branch == TreeBranch::Hidden) { continue; }
        nvgBeginPath(vg);
        moveTo(vg, layout[static_cast<std::size_t>(point.parent)].at);
        lineTo(vg, point.at);
        nvgStrokeColor(vg, themed(branchInk(point.branch)));
        nvgStrokeWidth(vg, point.branch == TreeBranch::Tuplet ? kTupletBranch : kBranch);
        nvgStroke(vg);
    }
    nvgBeginPath(vg);
    nvgCircle(vg, layout[0].at.x, layout[0].at.y, 1.6F);
    nvgFillColor(vg, themed(palette::panelAccent));
    nvgFill(vg);
}

void GrooverPatternWidget::drawLitGates(NVGcontext* vg,
                                        const Plane& plane,
                                        const DisplayFrame& frame) const
{
    const Pattern& playing = frame.playing.pattern;
    nvgSave(vg);
    if (plane.row()) { hang(vg, plane); }
    for (const int hit : frame.lit) {
        const auto slot = static_cast<std::size_t>(hit);
        nvgBeginPath(vg);
        addWedge(vg, plane, playing.start[slot], playing.end[slot], plane.inner,
                 view_ == Groover::PatternView::Swing ? plane.outer
                                                      : plane.height(playing.velocity[slot]));
        nvgFillColor(vg, themed(palette::panelAccent, frame.glow.level[slot]));
        nvgFill(vg);
    }
    nvgRestore(vg);
}

void GrooverPatternWidget::drawLitTree(NVGcontext* vg, const Built& built, const LitTree& lit) const
{
    nvgLineCap(vg, NVG_ROUND);
    for (int n = 1; n < built.treePoints(); ++n) {
        const auto j = static_cast<std::size_t>(n);
        const float glow = lit.glow.level[j];
        const TreePoint& point = lit.layout[j];
        if (glow <= 0.0F || point.branch == TreeBranch::Hidden) { continue; }
        nvgBeginPath(vg);
        moveTo(vg, lit.layout[static_cast<std::size_t>(point.parent)].at);
        lineTo(vg, point.at);
        nvgStrokeColor(vg, themed(palette::panelAccent, kHand * glow));
        nvgStrokeWidth(vg, kBranch + glow * (kLitBranch - kBranch));
        nvgStroke(vg);
    }
}

}  // namespace groover
