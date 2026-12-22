#include "GrooverScoreWidget.hpp"

#include "GrooverDisplay.hpp"

#include <algorithm>

#include "../../comp/Switch.hpp"

namespace groover {
namespace {

constexpr float kSpace = kScoreSpace;
constexpr float kFontSize = kScoreFontSize;
constexpr float kStaffY = kScoreStaffY;
constexpr float kStem = kScoreStem;
constexpr float kStemWidth = std::max(0.6F, 0.12F * kSpace);
constexpr float kStemFoot = 0.168F * kSpace;
constexpr float kBeam = 0.5F * kSpace;
constexpr float kBeamPitch = kScoreBeamPitch;
constexpr float kStub = 1.0F * kSpace;
constexpr float kThin = std::max(0.6F, 0.16F * kSpace);
constexpr float kBarHalf = 2.0F * kSpace;
constexpr float kBracketRise = kScoreBracketRise;
constexpr float kBracketStep = kScoreBracketStep;
constexpr float kHook = 0.6F * kSpace;
constexpr float kGroupWeight = 0.25F * kSpace;
constexpr float kGroupHook = 0.4F * kSpace;
constexpr float kDash = 0.5F * kSpace;
constexpr float kInset = kScoreSpace;
constexpr float kSignature = 0.92F * kFontSize + kSpace;

constexpr unsigned kRestBreve = 0xE4E2;
constexpr unsigned kFlag8th = 0xE240;
constexpr unsigned kTupletDigit = 0xE880;

float glyph(NVGcontext* vg, unsigned codePoint, float x, float y)
{
    const auto text = utf8(codePoint);
    return nvgText(vg, x, y, text.data(), nullptr);
}

void fillRect(NVGcontext* vg, float x0, float y0, float x1, float y1)
{ nvgRect(vg, x0, y0, x1 - x0, y1 - y0); }

float stemX(float x)
{ return x + kScoreHead - 0.5F * kStemWidth; }

}  // namespace

struct GrooverScoreWidget::Ink : rack::widget::Widget {
    const GrooverScoreWidget* display = nullptr;
    int cacheIndex = 0;
    void draw(const DrawArgs& args) override
    { display->drawInk(args.vg, cacheIndex); }
};

void appendNotation(Menu* menu, Groover* groover, const DisplayFrame& frame)
{
    menu->addChild(createMenuLabel("Notation (all channels)"));
    for (const auto note :
         {Groover::ClockNote::Half, Groover::ClockNote::Quarter, Groover::ClockNote::Eighth}) {
        const auto [numerator, denominator] = frame.scoreSignature(note);
        menu->addChild(createCheckMenuItem(
            std::to_string(numerator) + "/" + std::to_string(denominator), "",
            [groover, note]() { return groover->clockNote == note; },
            [groover, note]() { groover->clockNote = note; }));
    }
}

GrooverScoreWidget::GrooverScoreWidget(Groover* owner,
                                       Vec pos,
                                       Vec size,
                                       const DisplayFrame& frame,
                                       bool part)
    : module_(owner), part_(part), frame_(frame)
{
    box.pos = pos;
    box.size = size;
    for (int cacheIndex = 0; cacheIndex < 2; ++cacheIndex) {
        auto* cache = new rack::widget::FramebufferWidget;
        caches_[static_cast<std::size_t>(cacheIndex)] = cache;
        cache->box.size = size;
        auto* ink = new Ink;
        ink->display = this;
        ink->cacheIndex = cacheIndex;
        ink->box.size = size;
        cache->addChild(ink);
        addChild(cache);
    }
}

void GrooverScoreWidget::follow(bool redraw)
{
    const Built& built = frame_.drawn();
    const Groover::SkipMask strikes = frame_.shownStrikes(shows(Feature::Skips));
    const bool struck = strikes != struck_;
    struck_ = strikes;
    if (redraw) {
        const float largest = 1.0F / getRelativeZoom(getAncestorOfType<rack::app::ModuleWidget>());
        fit_ = fitScorePages(built.score, built.pattern, built.layout, built.marks,
                             static_cast<int>(frame_.clockNote), box.size.x - 2.0F * kInset,
                             kSignature, box.size.y, largest, pages_);
        if (part_ && module_ && !module_->multiChannel()) {
            fit_.offsetY = box.size.y * 0.5F - kStaffY * fit_.scale;
        }
    }
    if (struck || redraw) { this->redraw(); }
    const auto previous = turn_.pages;
    turn_.select(frame_.shown ? currentScorePage(built.score, built.pattern, built.layout, pages_,
                                                 frame_.scoreTick(), frame_.scoreSounding())
                              : -1,
                 redraw || !shows(Feature::Score));
    for (int cacheIndex = 0; cacheIndex < 2; ++cacheIndex) {
        if (previous[static_cast<std::size_t>(cacheIndex)] !=
            turn_.pages[static_cast<std::size_t>(cacheIndex)]) {
            caches_[static_cast<std::size_t>(cacheIndex)]->setDirty();
        }
    }
    advanceTurn(turn_, caches_);
}

void GrooverScoreWidget::redraw()
{
    for (auto* cache : caches_) {
        cache->setDirty();
    }
}

bool GrooverScoreWidget::shows(Feature feature) const
{
    if (module_ == nullptr) { return true; }
    const bool on = module_->displays(feature);
    return feature == Feature::Score ? scoreShown(module_->patternView, part_, on) : on;
}

void GrooverScoreWidget::draw(const DrawArgs& args)
{
    if (!shows(Feature::Score)) { return; }
    NVGcontext* vg = args.vg;
    nvgSave(vg);
    nvgIntersectScissor(vg, 0.0F, 0.0F, box.size.x, box.size.y);
    drawTurn(args, turn_, caches_);
    nvgRestore(vg);
}

void GrooverScoreWidget::drawLayer(const DrawArgs& args, int layer)
{
    Widget::drawLayer(args, layer);
    if (layer != 1 || !shows(Feature::Score) || !shows(Feature::ScoreGate)) { return; }
    const Built& built = frame_.drawn();
    const int pageIndex = turn_.pages[static_cast<std::size_t>(turn_.front)];
    if (frame_.lit.empty() || pageIndex < 0) { return; }
    const ScorePage& page = pages_.pages[static_cast<std::size_t>(pageIndex)];
    NVGcontext* vg = args.vg;
    nvgSave(vg);
    nvgIntersectScissor(vg, 0.0F, 0.0F, box.size.x, box.size.y);
    nvgGlobalAlpha(vg, turn_.mix);
    nvgTranslate(vg, kInset, fit_.offsetY);
    nvgScale(vg, fit_.scale, fit_.scale);
    nvgTranslate(vg, kSignature, 0.0F);
    for (const int slot : frame_.lit) {
        const int sounding = frame_.scoreSlot(slot);
        if (sounding < 0) { continue; }
        const float level = frame_.glow.level[static_cast<std::size_t>(slot)];
        const NVGcolor lit = themed(palette::panelAccent, kPlayedBeat * level);
        const int first = built.score.eventOf[static_cast<std::size_t>(sounding)];
        for (int i = first; i < built.score.eventCount &&
                            built.score.events[static_cast<std::size_t>(i)].slot == sounding;
             ++i) {
            const int position = scorePosition(built.score, built.layout, i);
            if (position < page.first || position >= page.end ||
                !built.score.events[static_cast<std::size_t>(i)].sounds(built.pattern)) {
                continue;
            }
            const float x = built.layout.x[static_cast<std::size_t>(i)] - page.left;
            const float x0 = x - 0.4F * kSpace;
            const float y0 = kStaffY - kStem - 0.4F * kSpace;
            const float w =
                scoreHeadWidth(scoreValue(built.score.events[static_cast<std::size_t>(i)],
                                          static_cast<int>(frame_.clockNote))) +
                0.8F * kSpace;
            const float h = kStem + 1.2F * kSpace;
            nvgBeginPath(vg);
            nvgEllipse(vg, x0 + 0.5F * w, y0 + 0.5F * h, 0.5F * w + kSpace, 0.5F * h + kSpace);
            nvgFillPaint(vg, nvgBoxGradient(vg, x0, y0, w, h, 0.5F * w, 2.0F * kSpace, lit,
                                            nvgTransRGBAf(lit, 0.0F)));
            nvgFill(vg);
        }
    }
    nvgRestore(vg);
}

int GrooverScoreWidget::musicFont(NVGcontext* vg) const
{
    const auto face = comp::loadPluginFont("res/fonts/SimTimeSig/SimTimeSig.otf");
    if (!face) { return -1; }
    nvgFontFaceId(vg, face->handle);
    nvgFontSize(vg, kFontSize);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    return face->handle;
}

void GrooverScoreWidget::drawInk(NVGcontext* vg, int cacheIndex) const
{
    const int page = turn_.pages[static_cast<std::size_t>(cacheIndex)];
    if (page < 0 || !frame_.shown || frame_.drawn().score.eventCount == 0 ||
        frame_.drawn().layout.events == 0 || musicFont(vg) < 0) {
        return;
    }
    nvgBeginPath(vg);
    const float staff = fit_.offsetY + kStaffY * fit_.scale;
    fillRect(vg, 0.0F, staff - 0.5F * kThin, box.size.x, staff + 0.5F * kThin);
    nvgFillColor(vg, themed(kScoreGrid));
    nvgFill(vg);
    nvgSave(vg);
    nvgTranslate(vg, kInset, fit_.offsetY);
    nvgScale(vg, fit_.scale, fit_.scale);
    const Groover::TimeSignature signature = frame_.scoreSignature();
    nvgFillColor(vg, themed(kScoreInk));
    drawDigits(vg, kTimeSigDigit, signature.numerator, 0.5F * (kSignature - kSpace),
               kStaffY - kSpace);
    drawDigits(vg, kTimeSigDigit, signature.denominator, 0.5F * (kSignature - kSpace),
               kStaffY + kSpace);
    nvgTranslate(vg, kSignature, 0.0F);
    drawPage(vg, pages_.pages[static_cast<std::size_t>(page)]);
    nvgRestore(vg);
}

Vec GrooverScoreWidget::signatureTop() const
{
    return {kInset + fit_.scale * 0.5F * (kSignature - kSpace),
            fit_.offsetY + fit_.scale * (kStaffY - 2.0F * kSpace)};
}

void GrooverScoreWidget::drawPage(NVGcontext* vg, const ScorePage& page) const
{
    const Built& s = frame_.drawn();
    const Score& score = s.score;
    const ScoreLayout& layout = s.layout;
    const NVGcolor ink = themed(kScoreInk);
    const NVGcolor grid = themed(kScoreGrid);
    const int last = page.end;
    const auto at = [&](int p) { return static_cast<std::size_t>(scoreEvent(score, layout, p)); };
    const auto x = [&](int p) { return layout.x[at(p)] - page.left; };
    const auto event = [&](int p) -> const ScoreEvent& { return score.events[at(p)]; };
    const auto on = [&](int p) { return event(p).sounds(s.pattern); };
    const auto value = [&](int p) {
        return scoreValue(event(p), static_cast<int>(frame_.clockNote));
    };
    const auto right = [&](int p) {
        return x(p) + (on(p) ? scoreHeadWidth(value(p)) : kScoreHead);
    };
    const auto dots = [&](int p, float glyphRight) {
        if (event(p).dots == 0) { return; }
        nvgBeginPath(vg);
        for (int d = 0; d < event(p).dots; ++d) {
            nvgCircle(vg, scoreDotX(glyphRight, d), kStaffY - 0.5F * kSpace, 0.16F * kSpace);
        }
        nvgFill(vg);
    };

    nvgBeginPath(vg);
    for (int b = 0; b < layout.barlineCount; ++b) {
        const ScoreBarline& bar = layout.barlines[static_cast<std::size_t>(b)];
        if (bar.before < page.first || bar.before > page.end) { continue; }
        const float at = bar.x - page.left;
        fillRect(vg, at - 0.5F * kThin, kStaffY - kBarHalf, at + 0.5F * kThin, kStaffY + kBarHalf);
    }
    if (page.end == layout.events && layout.loopEnd) {
        const float end = *layout.loopEnd - page.left;
        for (float y = kStaffY - kBarHalf - kSpace; y < kStaffY + kBarHalf + kSpace;
             y += 2.0F * kDash) {
            fillRect(vg, end - 0.5F * kThin, y, end + 0.5F * kThin, y + kDash);
        }
    }
    nvgFillColor(vg, grid);
    nvgFill(vg);

    ScoreBeamGroup group;
    nvgFillColor(vg, ink);
    for (int a = page.first; a < last; a = group.end) {
        groupScoreBeams(score, s.pattern, layout, static_cast<int>(frame_.clockNote), a, last,
                        group);
        for (int i = a; i < group.end; ++i) {
            const unsigned codePoint = on(i) ? kScoreHeads[scoreHead(value(i))]
                                             : kRestBreve + static_cast<unsigned>(value(i) + 1);
            const float left = event(i).bar ? scoreBarRestX(layout, i, value(i)) - page.left : x(i);
            dots(i, glyph(vg, codePoint, left, kStaffY));
        }
        nvgBeginPath(vg);
        for (int i = a; i < group.end; ++i) {
            if (!on(i) || !shows(Feature::Skips) || !frame_.struckSlot(event(i).slot)) { continue; }
            const float x0 = x(i) - 0.3F * kSpace;
            const float x1 = right(i) + 0.3F * kSpace;
            nvgMoveTo(vg, x0, kStaffY - 0.8F * kSpace);
            nvgLineTo(vg, x1, kStaffY + 0.8F * kSpace);
            nvgMoveTo(vg, x0, kStaffY + 0.8F * kSpace);
            nvgLineTo(vg, x1, kStaffY - 0.8F * kSpace);
        }
        nvgStrokeColor(vg, ink);
        nvgStrokeWidth(vg, kThin);
        nvgStroke(vg);
        const auto note = [&](int i) { return group.notes[static_cast<std::size_t>(i)].position; };
        const float top = scoreStemTop(group.levels);
        nvgBeginPath(vg);
        for (int i = 0; i < group.count; ++i) {
            if (!scoreStemmed(value(note(i)))) { continue; }
            const float stem = stemX(x(note(i)));
            fillRect(vg, stem - 0.5F * kStemWidth, top, stem + 0.5F * kStemWidth,
                     kStaffY - kStemFoot);
        }
        if (const auto flag = group.flag()) {
            glyph(vg, kFlag8th + 2U * static_cast<unsigned>(group.levels - 1),
                  stemX(x(*flag)) - 0.5F * kStemWidth, top);
        }
        for (int level = 1; level <= group.levels; ++level) {
            const float y = top + kBeamPitch * static_cast<float>(level - 1);
            for (int from = 0; const auto beam = group.beam(level, from); from = beam->last + 1) {
                float x0 = stemX(x(note(beam->first))) - 0.5F * kStemWidth;
                float x1 = stemX(x(note(beam->last))) + 0.5F * kStemWidth;
                if (beam->kind == ScoreBeamKind::RightStub) { x1 = x0 + kStub; }
                else if (beam->kind == ScoreBeamKind::LeftStub) {
                    x0 = x1 - kStub;
                }
                fillRect(vg, x0, y, x1, y + kBeam);
            }
        }
        nvgFill(vg);
    }

    nvgBeginPath(vg);
    const float tieY = kStaffY + 0.5F * kSpace;
    const auto tie = [vg, tieY](float x0, float x1) {
        nvgMoveTo(vg, x0, tieY);
        nvgBezierTo(vg, x0, tieY + 0.8F * kSpace, x1, tieY + 0.8F * kSpace, x1, tieY);
    };
    if (page.first > 0 && event(page.first - 1).tied && on(page.first)) {
        tie(-kInset, x(page.first));
    }
    for (int i = page.first; i < last; ++i) {
        if (!event(i).tied || !on(i) || i + 1 == layout.events) { continue; }
        tie(right(i), i + 1 < last ? x(i + 1) : page.width);
    }
    nvgStrokeColor(vg, ink);
    nvgStrokeWidth(vg, kThin);
    nvgStroke(vg);

    const auto bracket = [&](const ScoreTuplet& tuplet, int nest, int from, int to) {
        int beams = 0;
        for (int p = from; p <= to; ++p) {
            if (on(p)) { beams = std::max(beams, scoreBeams(value(p))); }
        }
        const float y =
            scoreStemTop(beams) - kBracketRise - kBracketStep * static_cast<float>(nest - 1);
        const float x0 = x(from);
        const float x1 = right(to);
        const float middle = 0.5F * (x0 + x1);
        const float gap =
            0.5F * kSpace + 0.5F * nvgTextBounds(vg, 0.0F, 0.0F,
                                                 utf8(kTupletDigit + tuplet.number).data(), nullptr,
                                                 nullptr);
        const bool opens = static_cast<int>(at(from)) == tuplet.first;
        const bool closes = static_cast<int>(at(to)) == tuplet.last;
        nvgBeginPath(vg);
        nvgMoveTo(vg, x0, y + (opens ? kHook : 0.0F));
        nvgLineTo(vg, x0, y);
        nvgLineTo(vg, middle - gap, y);
        nvgMoveTo(vg, middle + gap, y);
        nvgLineTo(vg, x1, y);
        nvgLineTo(vg, x1, y + (closes ? kHook : 0.0F));
        nvgStrokeWidth(vg, kThin);
        nvgStroke(vg);
        drawDigits(vg, kTupletDigit, tuplet.number, middle, y + 0.75F * kSpace);
    };
    for (int t = 0; t < score.tupletCount; ++t) {
        const ScoreTuplet& tuplet = score.tuplets[static_cast<std::size_t>(t)];
        const int nest = layout.nest[static_cast<std::size_t>(t)];
        const int opening = scorePosition(score, layout, tuplet.first);
        const int closing = scorePosition(score, layout, tuplet.last);
        const auto part = [&](int from, int to) {
            from = std::max(from, page.first);
            to = std::min(to, page.end - 1);
            if (from <= to) { bracket(tuplet, nest, from, to); }
        };
        if (opening > closing) {
            part(0, closing);
            part(opening, layout.events - 1);
        }
        else {
            part(opening, closing);
        }
    }

    const auto groupPart = [&](int g) {
        return scoreGroupPart(layout.groups[static_cast<std::size_t>(g)], page);
    };
    const float groupY = fit_.groupY;
    nvgBeginPath(vg);
    for (int g = 0; g < layout.groupCount; ++g) {
        if (const auto bar = groupPart(g)) {
            nvgMoveTo(vg, bar->x0, groupY - (bar->opens ? kGroupHook : 0.0F));
            nvgLineTo(vg, bar->x0, groupY);
            nvgLineTo(vg, bar->x1, groupY);
            nvgLineTo(vg, bar->x1, groupY - (bar->closes ? kGroupHook : 0.0F));
        }
    }
    const NVGcolor groupInk = themed(kEnteredGroupInk);
    nvgStrokeColor(vg, groupInk);
    nvgStrokeWidth(vg, kGroupWeight);
    nvgStroke(vg);
    nvgFillColor(vg, groupInk);
    nvgFontSize(vg, kScoreGroupDigits);
    for (int g = 0; g < layout.groupCount; ++g) {
        if (const auto bar = groupPart(g)) {
            drawDigits(vg, kTimeSigDigit, bar->size, 0.5F * (bar->x0 + bar->x1),
                       groupY + kScoreGroupLabel);
        }
    }
}

void GrooverScoreWidget::onButton(const ButtonEvent& e)
{
    if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_RIGHT && module_ != nullptr) {
        appendNotation(createMenu(), module_, frame_);
        e.consume(this);
        return;
    }
    Widget::onButton(e);
}

}  // namespace groover
