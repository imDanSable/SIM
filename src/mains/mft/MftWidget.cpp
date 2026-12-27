#include "DisplayServer.hpp"
#include "MftOsdWidget.hpp"
#include "MftPanel.hpp"
#include "TwisterColors.hpp"

#include <cmath>

#include "../../comp/Lcd.hpp"
#include "../../theme/ThemedModuleWidget.hpp"
#include "../../topology/SatelliteMenu.hpp"

namespace {

using Gesture = Mft::Gesture;
constexpr std::array kGestureNames{"turn", "shifted turn", "press"};
constexpr int kPortChars = 33;
constexpr int kOwnerChars = 29;
constexpr int kTargetChars = 9;
constexpr int kCenter = NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE;
constexpr float kRadius = 25.F;
using mft::kMiddle;
const Vec kCell{54.F, 61.5F};
const Rect kBanks{{51, 65}, {240, 17}};
const Rect kStatus{{8, 87}, {283, 17}};
const Rect kInspector{{228, 109}, {63, 64}};

const Rect kRefresh{{274, 36}, {17, 17}};
const Rect kIssues{{kStatus.pos.x + kStatus.size.x - 64, kStatus.pos.y}, {64, kStatus.size.y}};

Rect inspectorRow(bool other)
{
    const float h = kInspector.size.y / 2;
    return {kInspector.pos.plus({0, other ? h : 0}), {kInspector.size.x, h}};
}

Vec cellCentre(int position)
{ return {33.5F + kCell.x * (position % 4), 137.5F + kCell.y * (position / 4)}; }

struct PreviewPad {
    mft::SwitchAction action;
    uint8_t color;
    std::string_view turn;
    std::string_view second;
    bool detent = false;

    std::string_view target(Gesture gesture) const
    {
        if (gesture == Gesture::Turn) return turn;
        const bool shift = action == mft::SwitchAction::ShiftHold;
        return (gesture == Gesture::Shifted) == shift ? second : "";
    }
};

using enum mft::SwitchAction;
constexpr std::array<PreviewPad, Mft::kPositions> kPreviewPads{{
    {ShiftHold, 22, "Cutoff", "Resonance"},
    {CcToggle, 22, "Level", "Mute"},
    {CcHold, 22, "Drive", "", true},
    {ShiftHold, 22, "", ""},
    {CcHold, 70, "Envelope", "Gate"},
    {CcToggle, 70, "", "Bypass"},
    {CcHold, 70, "Decay", ""},
    {CcToggle, 70, "", ""},
    {ShiftHold, 105, "Pitch", "Fine"},
    {CcHold, 105, "", "Reset", true},
    {ShiftHold, 105, "Shape", ""},
    {CcToggle, 105, "", ""},
    {CcHold, 42, "Level", "Trigger"},
    {CcHold, 42, "", ""},
    {CcToggle, 42, "", "Mute"},
    {CcHold, 42, "", ""},
}};

mft::Panel previewPanel()
{
    mft::Panel panel;
    panel.banks = {1, Mft::kBanks};
    for (int position = 0; position < Mft::kPositions; ++position) {
        const auto& example = kPreviewPads[position];
        auto& pad = panel.pads[position];
        pad.face = mft::ControlFace{example.action, example.color, 64, example.detent};
        pad.rows.fill({.state = Mft::State::Ready,
                       .bank = panel.banks.active,
                       .bankCount = panel.banks.count});
        if (pad.face->isShiftSwitch())
            pad.rows[2].state = Mft::State::Shift;
        else
            pad.rows[1].state = Mft::State::Unsupported;
        if (example.action == CcToggle) pad.rows[2].state = Mft::State::Toggle;
    }
    return panel;
}

Rect sideRow(int row)
{ return {{228.F, 225.F + 43.F * row}, {63.F, 38.F}}; }

NVGcolor accent()
{ return palette::rgb(palette::panelAccent.forTheme(currentTheme())); }

NVGcolor selection()
{ return palette::rgb(palette::lcdCvIndicator.forTheme(currentTheme())); }

NVGcolor warning(ThemeId theme)
{
    const auto contrast = theme == ThemeId::Light ? palette::Color::black : palette::Color::white;
    return nvgLerpRGBA(palette::rgb(palette::overflowWarning), palette::rgb(contrast), 0.36F);
}

void lcd(NVGcontext* vg, Rect box)
{
    nvgSave(vg);
    nvgTranslate(vg, box.pos.x, box.pos.y);
    comp::drawLcdBackground(vg, box.size);
    nvgRestore(vg);
}

void bar(NVGcontext* vg, Vec p, float w, float h, NVGcolor color)
{
    nvgBeginPath(vg);
    nvgRoundedRect(vg, p.x - w / 2, p.y - h / 2, w, h, std::min(w, h) / 2);
    nvgFillColor(vg, color);
    nvgFill(vg);
}

struct Finish {
    NVGcolor top;
    NVGcolor bottom;
    NVGcolor rim;
};

void dome(NVGcontext* vg, Vec p, float radius, const Finish& finish)
{
    nvgBeginPath(vg);
    nvgCircle(vg, p.x, p.y, radius);
    nvgFillPaint(
        vg, nvgLinearGradient(vg, p.x, p.y - radius, p.x, p.y + radius, finish.top, finish.bottom));
    nvgFill(vg);
    nvgStrokeWidth(vg, 1.3F);
    nvgStrokeColor(vg, finish.rim);
    nvgStroke(vg);
}

void dot(NVGcontext* vg, Vec p, float radius, NVGcolor color)
{
    nvgBeginPath(vg);
    nvgCircle(vg, p.x, p.y, radius);
    nvgFillColor(vg, color);
    nvgFill(vg);
}

const Finish kDark{nvgRGB(66, 66, 73), nvgRGB(24, 24, 27), nvgRGB(15, 15, 17)};

void disc(NVGcontext* vg, Vec p, float radius, bool lit = false)
{
    const auto glow = palette::rgb(palette::switchGlowYellow);
    dot(vg, p.plus({0, 1}), radius, nvgRGBA(0, 0, 0, 120));
    dome(vg, p, radius, lit ? Finish{glow, glow, kDark.rim} : kDark);
}

void refreshGlyph(NVGcontext* vg, Vec p, NVGcolor ink)
{
    nvgSave(vg);
    nvgTranslate(vg, p.x, p.y);
    nvgScale(vg, 0.83F, 0.83F);
    nvgStrokeWidth(vg, 1.5F);
    nvgLineJoin(vg, NVG_ROUND);
    nvgStrokeColor(vg, ink);
    nvgBeginPath(vg);
    nvgArc(vg, 0, 0, 5, -0.1F, 5.45F, NVG_CW);
    nvgMoveTo(vg, -0.6F, -3.2F);
    nvgLineTo(vg, 3.7F, -3.2F);
    nvgLineTo(vg, 3.7F, -7.5F);
    nvgStroke(vg);
    nvgRestore(vg);
}

void path(NVGcontext* vg, std::initializer_list<Vec> points)
{
    nvgBeginPath(vg);
    nvgMoveTo(vg, points.begin()->x, points.begin()->y);
    for (const auto* p = points.begin() + 1; p != points.end(); ++p)
        nvgLineTo(vg, p->x, p->y);
}

void ring(NVGcontext* vg,
          float radius,
          float width,
          Mft::Look look,
          NVGcolor ink,
          bool detent,
          float gap = 0)
{
    const bool mapped = look == Mft::Look::Good;
    const bool error = look == Mft::Look::Error;
    const float top = nvgDegToRad(-90);
    const float half = nvgDegToRad(76);
    const float head = width * 1.15F / radius;
    const float start = top - half + (detent ? head : 0);
    const float end = top + half - head;
    nvgSave(vg);
    nvgLineCap(vg, NVG_BUTT);
    nvgStrokeColor(vg, ink);
    nvgFillColor(vg, ink);
    nvgStrokeWidth(vg, mapped ? width : error ? 2.2F : 1.5F);
    const auto line = [&](float from, float to) {
        const float dash = error ? 3.F / radius : to - from;
        const float step = error ? 5.4F / radius : dash;
        for (int i = 0; from + step * i < to; ++i) {
            const float a = from + step * i;
            nvgBeginPath(vg);
            nvgArc(vg, 0, 0, radius, a, std::min(a + dash, to), NVG_CW);
            nvgStroke(vg);
        }
    };
    if (gap > 0) {
        line(start, top - gap / radius);
        line(top + gap / radius, end);
    }
    else
        line(start, end);
    const auto tip = [&](float angle, float length) {
        const float h = width * (mapped ? 0.98F : 0.8F);
        nvgSave(vg);
        nvgRotate(vg, angle);
        nvgTranslate(vg, radius, 0);
        path(vg, {{-h, 0}, {h, 0}, {0, length}});
        nvgFill(vg);
        nvgRestore(vg);
    };
    tip(end, width * 1.4F);
    if (detent) tip(start, -width * 1.4F);
    nvgRestore(vg);
}

void mark(NVGcontext* vg, const mft::Pad& pad, Gesture gesture, NVGcolor ink, Mft::Look look)
{
    const bool mapped = look == Mft::Look::Good;
    nvgSave(vg);
    nvgLineCap(vg, NVG_ROUND);
    nvgLineJoin(vg, NVG_ROUND);
    nvgStrokeColor(vg, ink);
    nvgFillColor(vg, ink);
    const auto shape = [&] {
        nvgClosePath(vg);
        if (mapped) nvgFill(vg);
        nvgStrokeWidth(vg, mapped ? 1.F : 1.5F);
        nvgStroke(vg);
    };
    const auto shaft = [&] {
        nvgStrokeWidth(vg, mapped ? 2.8F : 1.6F);
        nvgStroke(vg);
    };
    const auto glyph = mft::glyph(gesture, pad.face);
    const bool lock = glyph == mft::Glyph::ShiftLock;
    switch (glyph) {
        case mft::Glyph::Shift:
        case mft::Glyph::ShiftLock: {
            const float foot = lock ? 1.8F : 5.F;
            ring(vg, 10, mapped ? 2.5F : 2.6F, look, ink, pad.hasDetent());
            nvgTranslate(vg, 0, 2.1F);
            nvgScale(vg, 0.88F, 0.88F);
            path(vg, {{-2.2F, foot},
                      {-2.2F, -0.6F},
                      {-5.6F, -0.6F},
                      {0, -6.4F},
                      {5.6F, -0.6F},
                      {2.2F, -0.6F},
                      {2.2F, foot}});
            shape();
            if (lock) {
                path(vg, {{-3.2F, 5.2F}, {3.2F, 5.2F}});
                nvgStrokeWidth(vg, mapped ? 2.4F : 1.5F);
                nvgStroke(vg);
            }
            break;
        }
        case mft::Glyph::Latched:
            path(vg, {{0, -7.6F}, {0, 2.6F}});
            shaft();
            path(vg, {{-4.6F, 3.6F}, {4.6F, 3.6F}, {0, 7.6F}});
            shape();
            break;
        case mft::Glyph::Momentary:
            path(vg, {{-4.7F, -7}, {-4.7F, 2.4F}});
            nvgArc(vg, 0, 2.4F, 4.7F, NVG_PI, 0, NVG_CCW);
            nvgLineTo(vg, 4.7F, -2);
            shaft();
            path(vg, {{0.7F, -3.4F}, {8.7F, -3.4F}, {4.7F, -7.4F}});
            shape();
            break;
        case mft::Glyph::UnknownPress: bar(vg, {}, 7, mapped ? 2.8F : 1.6F, ink); break;
    }
    nvgRestore(vg);
}

void corners(NVGcontext* vg, float half, float arm, float width, NVGcolor ink, NVGcolor halo)
{
    nvgLineCap(vg, NVG_ROUND);
    nvgLineJoin(vg, NVG_ROUND);
    for (const bool under : {true, false}) {
        nvgStrokeWidth(vg, under ? width + 1.8F : width);
        nvgStrokeColor(vg, under ? halo : ink);
        for (const float x : {-1.F, 1.F}) {
            for (const float y : {-1.F, 1.F}) {
                path(vg, {{x * half, y * (half - arm)},
                          {x * half, y * half},
                          {x * (half - arm), y * half}});
                nvgStroke(vg);
            }
        }
    }
}

NVGcolor detentInk(uint8_t color)
{
    const float blue = color / 127.F;
    const float brightest = std::max(blue, 1.F - blue);
    const auto lift = [&](float value) { return 0.22F + 0.78F * value / brightest; };
    return nvgRGBf(lift(1.F - blue), 0.22F, lift(blue));
}

Mft::Look lookOf(const mft::Pad& pad, Gesture gesture, const PreviewPad* example)
{ return example && !example->target(gesture).empty() ? Mft::Look::Good : pad[gesture].look(); }

struct CellColors {
    NVGcolor panel, text, mapped, free, error, faded;
    NVGcolor shadow, well, strip, turnHalo, middleHalo;
    Finish knob, cap, flat;
};

CellColors cellColors(ThemeId theme)
{
    using palette::Color;
    using palette::rgb;
    const auto panel = rgb(palette::panelBackground.forTheme(theme));
    const auto text = rgb(palette::panelText.forTheme(theme));
    const auto mapped = rgb(palette::lcdCvIndicatorClamped.forTheme(theme));
    if (theme == ThemeId::Light) {
        const auto ground = rgb(palette::lcdBackground.light);
        const auto well = rgb(Color::graphite);
        return {.panel = panel,
                .text = text,
                .mapped = mapped,
                .free = nvgLerpRGBA(ground, rgb(Color::neutralGray), 0.62F),
                .error = warning(theme),
                .faded = nvgLerpRGBA(panel, text, 0.42F),
                .shadow = nvgRGBA(0, 0, 0, 51),
                .well = well,
                .strip = well,
                .turnHalo = ground,
                .middleHalo = rgb(Color::snow),
                .knob = {nvgRGB(238, 238, 239), nvgRGB(218, 218, 221), rgb(Color::mutedGray)},
                .cap = {rgb(Color::offWhite), nvgRGB(210, 210, 214), rgb(Color::coolGray)},
                .flat = {panel, panel, nvgRGB(178, 178, 182)}};
    }
    const auto well = nvgRGB(12, 12, 16);
    return {.panel = panel,
            .text = text,
            .mapped = mapped,
            .free = nvgLerpRGBA(nvgRGB(46, 46, 51), rgb(Color::paleGray), 0.5F),
            .error = warning(theme),
            .faded = nvgLerpRGBA(panel, text, 0.4F),
            .shadow = nvgRGBA(0, 0, 0, 120),
            .well = well,
            .strip = kDark.bottom,
            .turnHalo = well,
            .middleHalo = well,
            .knob = kDark,
            .cap = {nvgRGB(75, 75, 84), nvgRGB(43, 43, 48), nvgRGB(18, 18, 20)},
            .flat = {panel, panel, nvgRGB(23, 23, 26)}};
}

void drawCell(NVGcontext* vg,
              const mft::Pad& pad,
              int position,
              std::optional<Gesture> selected,
              float pulse,
              const PreviewPad* example)
{
    const auto colors = cellColors(currentTheme());
    const auto inkFor = [&](Mft::Look look) {
        return look == Mft::Look::Good    ? colors.mapped
               : look == Mft::Look::Error ? colors.error
                                          : colors.free;
    };
    const auto p = cellCentre(position);
    nvgSave(vg);
    nvgTranslate(vg, p.x, p.y);

    dot(vg, {0, 1}, kRadius, colors.shadow);
    dome(vg, {}, kRadius, colors.knob);
    const float radius = (kMiddle + kRadius) / 2 + 0.2F;
    const bool noTurn = pad[Gesture::Turn].cannotMap();
    if (noTurn)
        dot(vg, {}, kRadius - 0.6F, colors.panel);
    else {
        const auto look = lookOf(pad, Gesture::Turn, example);
        ring(vg, radius, (kRadius - kMiddle) * 0.36F, look, inkFor(look), pad.hasDetent(),
             pad.hasDetent() ? 5.F : 0.F);
    }

    const auto gesture = selected ? pad.shownSecondary(*selected) : pad.secondary();
    const float cap = kMiddle - 0.6F;
    if (pad[gesture].cannotMap())
        dome(vg, {}, cap, colors.flat);
    else {
        dome(vg, {}, cap, colors.cap);
        const auto look = lookOf(pad, gesture, example);
        if (look == Mft::Look::Error)
            comp::drawLcdText(vg, "!", {0, 0.5F}, 17.F, inkFor(look));
        else {
            nvgSave(vg);
            nvgScale(vg, cap / 11.8F, cap / 11.8F);
            mark(vg, pad, gesture, inkFor(look), look);
            nvgRestore(vg);
        }
    }

    if (pad.face) {
        const auto rgb = mft::kKnobColors[pad.face->knobColor];
        const Vec strip{0, kRadius - 4.4F};
        bar(vg, strip, 18, 5, colors.strip);
        bar(vg, strip, 16, 3, nvgRGB((rgb >> 8) * 17, ((rgb >> 4) & 15) * 17, (rgb & 15) * 17));
    }
    if (pad.hasDetent() && !noTurn) {
        dot(vg, {0, -radius}, 3.7F, colors.well);
        dot(vg, {0, -radius}, 2.7F, detentInk(pad.face->detentColor));
    }
    if (selected) {
        const bool dead = pad[*selected].cannotMap();
        nvgGlobalAlpha(vg, pulse);
        if (*selected == Gesture::Turn)
            corners(vg, kRadius + 0.2F, 8, 2.4F, dead ? colors.faded : accent(), colors.turnHalo);
        else
            corners(vg, kMiddle * 0.94F, kMiddle * 0.42F, 2.2F, dead ? colors.faded : colors.text,
                    colors.middleHalo);
    }
    nvgRestore(vg);
}

struct MftButtonWidget : widget::OpaqueWidget {
    std::function<void()> action;
    std::function<std::string()> tip;

    MftButtonWidget(Rect area,
                    std::function<void()> click = {},
                    std::function<std::string()> tooltip = {})
        : action(std::move(click)), tip(std::move(tooltip))
    { box = area; }
    MftButtonWidget(const MftButtonWidget&) = delete;
    MftButtonWidget& operator=(const MftButtonWidget&) = delete;
    ~MftButtonWidget() override
    { hideTip(); }

    void step() override
    {
        if (tooltip_) { tooltip_->text = tip(); }
        OpaqueWidget::step();
    }

    void onEnter(const EnterEvent&) override
    {
        if (!tip || !settings::tooltips || tooltip_) { return; }
        tooltip_ = new ui::Tooltip;
        tooltip_->text = tip();
        APP->scene->addChild(tooltip_);
    }

    void onLeave(const LeaveEvent&) override
    { hideTip(); }

    void onButton(const ButtonEvent& e) override
    {
        OpaqueWidget::onButton(e);
        if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT && action) { action(); }
    }

   private:
    ui::Tooltip* tooltip_ = nullptr;

    void hideTip()
    {
        if (!tooltip_) { return; }
        APP->scene->removeChild(tooltip_);
        delete tooltip_;
        tooltip_ = nullptr;
    }
};

struct MftCellWidget : MftButtonWidget {
    MftButtonWidget* learn;
    std::function<void(Vec)> pick;

    MftCellWidget(int position,
                  MftButtonWidget* learn,
                  std::function<void(Vec)> click,
                  std::function<std::string()> tooltip)
        : MftButtonWidget({cellCentre(position).minus(kCell.div(2)), kCell},
                          {},
                          std::move(tooltip)),
          learn(learn),
          pick(std::move(click))
    {
    }

    void onButton(const ButtonEvent& e) override
    {
        MftButtonWidget::onButton(e);
        if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT)
            pick(e.pos.minus(box.size.div(2)));
    }

    void onDoubleClick(const DoubleClickEvent&) override
    { APP->event->setSelectedWidget(learn); }
};

struct MftPortWidget : MftButtonWidget {
    std::string label;

    MftPortWidget(float y, std::string text, std::function<void()> click)
        : MftButtonWidget(comp::lcdBox({160, y}, {218, 14}), std::move(click)),
          label(std::move(text))
    {
    }

    void draw(const DrawArgs& args) override
    {
        comp::drawLcdBackground(args.vg, box.size);
        nvgSave(args.vg);
        nvgIntersectScissor(args.vg, 3, 0, box.size.x - 6, box.size.y);
        comp::drawLcdText(args.vg, label, box.size.mult(0.5F), comp::kLcdTextSize,
                          palette::rgb(palette::panelAccent.forTheme(currentTheme())));
        nvgRestore(args.vg);
    }
};

struct MftLearnWidget : MftButtonWidget {
    MftLearnWidget() : MftButtonWidget(sideRow(0)) {}

    int position = 0;
    Mft::Gesture gesture = Mft::Gesture::Turn;
    uint64_t bankVisit{};
    Mft::Warning shown{};
    std::string_view error;

    struct ClickLayer : widget::TransparentWidget {
        void step() override
        { box.size = parent->box.size; }

        void onButton(const ButtonEvent& e) override
        {
            auto* learn = dynamic_cast<MftLearnWidget*>(APP->event->getSelectedWidget());
            if (!learn || requestedDelete) return;
            if (e.action != GLFW_PRESS) return;
            if (e.button != GLFW_MOUSE_BUTTON_LEFT) {
                APP->event->setSelectedWidget(nullptr);
                return;
            }

            widget::EventContext context;
            HoverEvent hover;
            hover.context = &context;
            hover.pos = e.pos;
            parent->onHover(hover);
            auto* param = learn->controlAt(context.target);
            if (param)
                e.consume(learn->keepLearningAfter(*param) ? learn : nullptr);
            else if (context.target == learn)
                e.consume(nullptr);
        }
    };
    ClickLayer* layer = nullptr;

    void onSelect(const SelectEvent& e) override
    {
        auto* m = mapper();
        const auto status = m ? m->status(position, -1, gesture) : Mft::Status{};
        if (!status.canLearn()) {
            e.setTarget(nullptr);
            return;
        }
        bankVisit = status.bankVisit;
        shown = {};
        error = {};
        layer = new ClickLayer;
        layer->box.size = APP->scene->box.size;
        APP->scene->addChild(layer);
    }

    void onDeselect(const DeselectEvent&) override
    {
        layer->requestDelete();
        layer = nullptr;
    }

    void onSelectKey(const SelectKeyEvent& e) override
    {
        if (e.key != GLFW_KEY_ESCAPE) return;
        e.consume(this);
        if (e.action == GLFW_PRESS) APP->event->setSelectedWidget(nullptr);
    }

    ParamWidget* controlAt(Widget* target)
    {
        if (!target) return nullptr;
        auto* param = dynamic_cast<ParamWidget*>(target);
        if (!param) param = target->getAncestorOfType<ParamWidget>();
        const auto* m = mapper();
        return param && m && m->canLearnTarget(param->module, gesture) ? param : nullptr;
    }

    bool keepLearningAfter(ParamWidget& param)
    {
        auto* m = mapper();
        if (!m) return false;
        const auto result = param.module ? m->learn(param.module->id, param.paramId, position,
                                                    gesture, bankVisit, shown)
                                         : MftAssignment::Result::InvalidTarget;
        shown = {};
        error = mft::learnError(result);
        const auto status = m->status(position, -1, gesture);
        const int next = status.positionAfterLearn(bankVisit, position, result,
                                                   m->nextPosition(position, gesture));
        if (next < 0) return false;
        position = next;
        return true;
    }

   private:
    Mft* mapper()
    {
        auto* widget = getAncestorOfType<ModuleWidget>();
        return widget ? widget->getModule<Mft>() : nullptr;
    }
};

struct MftBankButtonWidget : ParamWidget {
    void onButton(const ButtonEvent& e) override
    {
        ParamWidget::onButton(e);
        if (!module || e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        if (static_cast<Mft*>(module)->selectBank(paramId - Mft::PARAM_BANK)) return;
        if (auto* learn = dynamic_cast<MftLearnWidget*>(APP->event->getSelectedWidget()))
            e.consume(learn);
    }
};

struct MftBankRowWidget : widget::Widget {
    MftBankRowWidget(Mft* module, const mft::Panel::Banks& banks) : banks_(banks)
    {
        box = kBanks;
        for (int bank = 0; bank < Mft::kBanks; ++bank) {
            const auto cell = bankCell(bank);
            auto* button =
                createParam<MftBankButtonWidget>(cell.pos, module, Mft::PARAM_BANK + bank);
            button->box.size = cell.size;
            addChild(button);
        }
    }

    void draw(const DrawArgs& args) override
    {
        auto* vg = args.vg;
        comp::drawLcdBackground(vg, box.size);
        for (int bank = 0; bank < Mft::kBanks; ++bank) {
            const auto cell = bankCell(bank);
            const Vec p = cell.getCenter();
            const bool active = bank == banks_.active;
            if (active) {
                nvgBeginPath(vg);
                nvgRoundedRect(vg, cell.pos.x + 0.5F, cell.pos.y + 0.5F, cell.size.x - 1,
                               cell.size.y - 1, 2);
                nvgFillColor(vg, accent());
                nvgFill(vg);
            }
            else if (bank > 0)
                bar(vg, {cell.pos.x, p.y}, 0.6F, cell.size.y - 1,
                    palette::rgb(palette::lcdOutline));
            const auto ink = active ? palette::rgb(palette::lcdBackground.forTheme(currentTheme()))
                             : bank < banks_.count
                                 ? selection()
                                 : palette::rgb(palette::panelText.forTheme(currentTheme()), 95);
            comp::drawLcdText(vg, std::to_string(bank + 1), p, 10.5F, ink);
        }
        Widget::draw(args);
    }

   private:
    const mft::Panel::Banks& banks_;

    static Rect bankCell(int bank)
    {
        const float w = kBanks.size.x / Mft::kBanks;
        return {{w * bank, 0}, {w, kBanks.size.y}};
    }
};

void selectPort(Mft& module, midi::Port& port)
{
    auto* menu = createMenu();
    menu->addChild(createSubmenuItem(
        "Driver", port.getDriver() ? port.getDriver()->getName() : "", [&](ui::Menu* drivers) {
            for (int id : midi::getDriverIds()) {
                drivers->addChild(createMenuItem(
                    midi::getDriver(id)->getName(), CHECKMARK(port.getDriverId() == id),
                    [&, id] { module.selectPort(port, {id, {}, true}); }));
            }
        }));
    auto addDevice = [&](int id) {
        const mft::SavedPort selection{port.getDriverId(), id < 0 ? "" : port.getDeviceName(id)};
        menu->addChild(createMenuItem(id < 0 ? "None" : selection.device,
                                      CHECKMARK(port.getDeviceId() == id),
                                      [&, selection] { module.selectPort(port, selection); }));
    };
    addDevice(-1);
    for (int id : port.getDeviceIds()) {
        addDevice(id);
    }
}

const char* switchName(mft::SwitchAction action)
{
    constexpr std::array kActions{"CC hold",      "CC toggle", "Note hold",   "Note toggle",
                                  "Reset",        "Inv reset", "Fine adjust", "Shift hold",
                                  "Shift toggle", "Program",   "Disabled",    "MCU button"};
    const auto i = static_cast<size_t>(action);
    return i < kActions.size() ? kActions[i] : "Unsupported";
}

ParamQuantity* mappedParameter(const Mft::Status& status)
{
    auto* rack = APP->scene ? APP->scene->rack : nullptr;
    auto* panel = rack && status.moduleId >= 0 ? rack->getModule(status.moduleId) : nullptr;
    auto* target = panel ? panel->getModule() : nullptr;
    return target && target->model &&
                   static_cast<size_t>(status.paramId) < target->paramQuantities.size()
               ? target->getParamQuantity(status.paramId)
               : nullptr;
}

constexpr std::array kOverlayModes{"Off", "Active row", "Pinned grid", "Timed grid"};

void overlayMenu(ui::Menu* menu, Mft::Osd& osd)
{
    for (size_t i = 0; i < kOverlayModes.size(); ++i) {
        const auto mode = static_cast<Mft::Osd::Mode>(i);
        menu->addChild(createCheckMenuItem(
            kOverlayModes[i], "", [&osd, mode] { return osd.mode == mode; },
            [&osd, mode] { osd.mode = mode; }));
    }
    menu->addChild(new MenuSeparator);
    const auto percent = [](float size) { return string::f("%.0f%%", size * 100.F); };
    menu->addChild(createSubmenuItem("Size", percent(osd.size), [&osd, percent](ui::Menu* sizes) {
        for (float size : {mft::OsdLayout::kMinSize, .8F, 1.F, 1.25F, 1.5F, 2.F})
            sizes->addChild(createCheckMenuItem(
                percent(size), "", [&osd, size] { return osd.size == size; },
                [&osd, size] { osd.size = size; }));
    }));
    std::vector<std::string> timeouts;
    for (double seconds : Mft::Osd::kTimeouts)
        timeouts.push_back(string::f("%g s", seconds));
    menu->addChild(createIndexSubmenuItem(
        "Timeout", timeouts,
        [&osd] {
            return std::find(osd.kTimeouts.begin(), osd.kTimeouts.end(), osd.timeout) -
                   osd.kTimeouts.begin();
        },
        [&osd](size_t index) { osd.timeout = osd.kTimeouts[index]; }));
}

struct MftWidget : ThemedModuleWidget {
    explicit MftWidget(Mft* module) : ThemedModuleWidget("MFT")
    {
        setModule(module);
        addChild(learn_ = new MftLearnWidget);
        for (int i = 0; i < Mft::kPositions; ++i) {
            addChild(new MftCellWidget(
                i, learn_, [this, i](Vec at) { select(i, panel_.pads[i].gestureAt(at)); },
                [this, i] { return links(i); }));
        }
        for (const bool other : {false, true}) {
            addChild(new MftButtonWidget(
                inspectorRow(other),
                [this, other] {
                    const auto& pad = panel_.pads[learn_->position];
                    select(learn_->position, pad.rowGesture(other, learn_->gesture));
                },
                [this] { return links(learn_->position); }));
        }
        addChild(new MftButtonWidget(sideRow(1), [this, module] {
            const auto& selected = selectedStatus();
            if (module && selected.canClear())
                module->clear(learn_->position, selected.bank, learn_->gesture, selected.bankVisit);
        }));
        addChild(new MftButtonWidget(
            sideRow(2),
            [this] {
                const int next = panel_.nextFree(learn_->position, learn_->gesture);
                if (next >= 0) learn_->position = next;
            },
            [] { return "Select the next unassigned control for this gesture"; }));
        addChild(input_ = new MftPortWidget(36, "Select input", [module] {
                     if (module) selectPort(*module, module->input());
                 }));
        addChild(output_ = new MftPortWidget(53, "Select output", [module] {
                     if (module) selectPort(*module, module->output());
                 }));
        addChild(new MftButtonWidget(
            kRefresh,
            [module] {
                if (module) module->readTwister();
            },
            [] { return "Read Twister"; }));
        addChild(new MftBankRowWidget(module, panel_.banks));
        addChild(new MftButtonWidget(kIssues, [this] {
            const auto issues = panel_.issues(learn_->position, learn_->gesture);
            if (!learn_->layer && issues.count) select(issues.position, issues.gesture);
        }));
        if (!module) {
            panel_ = previewPanel();
            input_->label = output_->label = "MIDI Fighter Twister";
        }
    }

    void appendContextMenu(ui::Menu* menu) override
    {
        ThemedModuleWidget::appendContextMenu(menu);
        auto* m = getModule<Mft>();
        if (!m) return;
        appendHomeLabel(menu, *this);
        menu->addChild(createIndexSubmenuItem(
            "Auto-advance", {"Disabled", "Skip assigned", "Overwrite assigned"},
            [m] { return static_cast<size_t>(m->advance); },
            [m](size_t mode) { m->advance = static_cast<Mft::Advance>(mode); }));
        menu->addChild(createSubmenuItem("Display", "", [this, m](ui::Menu* options) {
            options->addChild(createIndexSubmenuItem(
                "Labels", {"Module and parameter", "Module", "Parameter"},
                [m] { return static_cast<size_t>(m->display.labels); },
                [m](size_t mode) { m->display.labels = static_cast<Mft::Display::Labels>(mode); }));
            options->addChild(createIndexSubmenuItem(
                "Rotation display", {"Numbers", "Bars", "Bars and numbers"},
                [m] { return static_cast<size_t>(m->display.rotation); },
                [m](size_t mode) {
                    m->display.rotation = static_cast<Mft::Display::Rotation>(mode);
                }));
            options->addChild(createBoolPtrMenuItem("Units", "", &m->display.units));
            options->addChild(createSubmenuItem("Press and shift", "", [m](ui::Menu* submenu) {
                auto& display = m->display;
                auto* glyphs = createBoolPtrMenuItem("Glyphs", "", &display.secondaryGlyphs);
                glyphs->disabled = !display.showSecondary();
                const auto addField = [&](const char* label, bool* field) {
                    submenu->addChild(createCheckMenuItem(
                        label, "", [field] { return *field; },
                        [m, glyphs, field] {
                            *field = !*field;
                            glyphs->disabled = !m->display.showSecondary();
                        }));
                };
                addField("Labels", &display.secondaryLabels);
                addField("Values", &display.secondaryValues);
                submenu->addChild(glyphs);
            }));
            options->addChild(createBoolPtrMenuItem("Knob colour", "", &m->display.knobColor));
            options->addChild(createBoolPtrMenuItem("Top bar", "", &m->display.topBar));
            options->addChild(createSubmenuItem("Truncate", "", [m](ui::Menu* limits) {
                std::vector<std::string> counts{"Off"};
                for (int i = 1; i <= Mft::Display::kMaxLength; ++i)
                    counts.push_back(std::to_string(i));
                constexpr std::array kFields{"Module", "Parameter", "Value", "Unit"};
                for (size_t i = 0; i < kFields.size(); ++i)
                    limits->addChild(
                        createIndexPtrSubmenuItem(kFields[i], counts, &m->display.lengths[i]));
                limits->addChild(new MenuSeparator);
                std::vector<std::string> precision{"Off"};
                for (int digits = 0; digits <= Mft::Display::kMaxDecimals; ++digits)
                    precision.push_back(std::to_string(digits));
                limits->addChild(createIndexSubmenuItem(
                    "Decimal places", precision,
                    [m] { return static_cast<size_t>(m->display.decimals + 1); },
                    [m](size_t index) { m->display.decimals = static_cast<int>(index) - 1; }));
            }));
            options->addChild(createBoolPtrMenuItem("All caps", "", &m->display.caps));
            options->addChild(new MenuSeparator);
            options->addChild(createIndexSubmenuItem(
                "Theme", {"Dark", "Light"}, [m] { return static_cast<size_t>(m->display.light); },
                [m](size_t mode) { m->display.light = mode == 1; }));
            options->addChild(new MenuSeparator);
            options->addChild(
                createMenuItem("Save as default", "", [m] { Mft::defaultDisplay = m->display; }));
            options->addChild(
                createMenuItem("Load defaults", "", [m] { m->display = Mft::defaultDisplay; }));
            options->addChild(new MenuSeparator);
            options->addChild(
                createSubmenuItem("Rack display", kOverlayModes[static_cast<size_t>(m->osd.mode)],
                                  [m](ui::Menu* menu) { overlayMenu(menu, m->osd); }));
            options->addChild(createSubmenuItem(
                "Network",
                !m->network.enabled                                   ? "Off"
                : !server_.error().empty()                            ? "Retrying"
                : m->network.ip == mft::DisplayServer::kAllInterfaces ? "All IPv4 interfaces"
                                                                      : server_.url(),
                [this, m](ui::Menu* menu) { networkMenu(menu, m->network); }));
        }));
        const int position = learn_->position;
        for (const auto gesture : mft::kGestures) {
            for (int bank = 0; bank < Mft::kBanks; ++bank) {
                const auto mapping = m->status(position, bank, gesture);
                if (!mapping.showClearInMenu()) continue;
                std::string label = mapping.conflict ? "Restore conflict" : "";
                if (auto* quantity = mappedParameter(mapping)) {
                    if (!label.empty()) label += " / ";
                    label += quantity->module->model->name + " / " + quantity->getLabel();
                }
                menu->addChild(createMenuItem(
                    string::f("Clear %s %d in bank %d", kGestureNames[static_cast<int>(gesture)],
                              position + 1, bank + 1),
                    label, [m, position, bank, gesture] { m->clear(position, bank, gesture); }));
            }
        }
    }

    void step() override
    {
        ThemedModuleWidget::step();
        auto* m = getModule<Mft>();
        if (!m) return;
        const double now = system::getTime();
        m->service(now);
        server_.apply(*m, page_, now);
        server_.step(*m, now);
        const auto visit = selectedStatus().bankVisit;
        m->readPanel(panel_);
        learn_->gesture = panel_.pads[learn_->position].reselect(learn_->gesture, visit);
        auto* in = m->input().getDevice();
        auto* out = m->output().getDevice();
        input_->label = in ? string::ellipsize(in->getName(), kPortChars) : "Select input";
        output_->label = out ? string::ellipsize(out->getName(), kPortChars) : "Select output";
        if (learn_->layer && !selectedStatus().canLearn(learn_->bankVisit))
            APP->event->setSelectedWidget(nullptr);

        if (m->osd.mode == Mft::Osd::Mode::Off)
            osd_.reset();
        else if (!osd_)
            APP->scene->rackScroll->addChild((osd_ = std::make_unique<MftOsdWidget>(*m)).get());
        if (osd_) osd_->view = m->osdView(now, osd_->isHeld());
    }

    void draw(const DrawArgs& args) override
    {
        ThemedModuleWidget::draw(args);
        auto* vg = args.vg;
        auto* m = getModule<Mft>();
        const auto& status = selectedStatus();
        comp::drawSwitchLabel(vg, "midi in", 28, 36, kCenter, {});
        comp::drawSwitchLabel(vg, "midi out", 28, 53, kCenter, {});
        comp::drawSwitchLabel(vg, "bank", 28, 73.5F, kCenter, {});
        disc(vg, kRefresh.getCenter(), 8);
        refreshGlyph(vg, kRefresh.getCenter(),
                     Mft::readLook(status.state) == Mft::Look::Error ? warning(ThemeId::Dark)
                                                                     : nvgRGB(248, 248, 248));
        drawStatus(vg, m, status);
        const bool learning = learn_->layer != nullptr;
        const auto pulse =
            learning ? static_cast<float>(0.55 + 0.45 * std::cos(system::getTime() * 4)) : 1.F;
        for (int i = 0; i < Mft::kPositions; ++i)
            drawCell(vg, panel_.pads[i], i,
                     i == learn_->position ? std::optional{learn_->gesture} : std::nullopt, pulse,
                     m ? nullptr : &kPreviewPads[i]);
        const auto* example = m ? nullptr : &kPreviewPads[learn_->position];
        drawInspector(vg, panel_.pads[learn_->position], example);
        drawAction(vg, 0, learning ? "stop" : "learn", status.canLearn(), learning);
        drawAction(vg, 1, "clear",
                   example ? !example->target(learn_->gesture).empty() : status.canClear());
        drawAction(vg, 2, "next free", panel_.nextFree(learn_->position, learn_->gesture) >= 0);
    }

   private:
    void select(int position, Gesture gesture)
    {
        learn_->position = position;
        learn_->gesture = gesture;
    }

    const Mft::Status& selectedStatus() const
    { return panel_.pads[learn_->position][learn_->gesture]; }

    void drawStatus(NVGcontext* vg, const Mft* m, const Mft::Status& status)
    {
        lcd(vg, kStatus);
        const Vec middle = kStatus.getCenter();
        if (learn_->layer && m) {
            const auto* param = learn_->controlAt(APP->event->getHoveredWidget());
            const auto* owner = param && param->module
                                    ? APP->engine->getParamHandle(param->module->id, param->paramId)
                                    : nullptr;
            learn_->shown = {};
            if (owner && status.wouldReplace(param->module->id, param->paramId)) {
                comp::drawLcdText(
                    vg,
                    "Click to replace: " + string::ellipsize(m->mappingLabel(owner), kOwnerChars),
                    middle, 9.5F);
                learn_->shown = {param->module->id, param->paramId, owner};
            }
            else
                comp::drawLcdText(
                    vg, learn_->error.empty() ? "Click a control   Esc to cancel" : learn_->error,
                    middle, 9.5F);
            return;
        }
        const int count = panel_.issues(learn_->position, learn_->gesture).count;
        const auto problem = warning(currentTheme());
        const bool error =
            status.look() == Mft::Look::Error || Mft::readLook(status.state) == Mft::Look::Error;
        bar(vg, {17, middle.y}, 5, 5, error ? problem : accent());
        comp::drawLcdText(vg, status.message(), {25, middle.y}, 9.5F,
                          palette::rgb(palette::panelText.forTheme(currentTheme())),
                          NVG_ALIGN_LEFT);
        comp::drawLcdText(vg, status.recovery(), {186, middle.y}, 8.F, accent());
        if (count)
            comp::drawLcdText(vg, string::f("%d issue%s", count, count == 1 ? "" : "s"),
                              kIssues.getCenter(), 9.5F, problem);
    }

    void drawInspector(NVGcontext* vg, const mft::Pad& pad, const PreviewPad* example) const
    {
        lcd(vg, kInspector);
        for (const bool other : {false, true}) {
            const auto g = pad.rowGesture(other, learn_->gesture);
            const auto& state = pad[g];
            const auto row = inspectorRow(other);
            const Vec p{row.pos.x + 12, row.getCenter().y};
            if (other)
                bar(vg, {row.getCenter().x, row.pos.y}, row.size.x - 1, 0.6F,
                    palette::rgb(palette::lcdOutline));
            const bool selected = learn_->gesture == g;
            if (selected) bar(vg, p.minus({10, 0}), 2, row.size.y - 2, selection());
            const auto ink = state.look() == Mft::Look::Error ? warning(currentTheme())
                             : selected ? accent()
                                        : palette::rgb(palette::panelText.forTheme(currentTheme()),
                                                       state.canLearn() || state.saved ? 255 : 125);
            const auto look = lookOf(pad, g, example);
            nvgSave(vg);
            nvgTranslate(vg, p.x, p.y);
            nvgScale(vg, 0.72F, 0.72F);
            if (g == Gesture::Turn)
                ring(vg, 9, 3, look, ink, pad.hasDetent());
            else
                mark(vg, pad, g, ink, look);
            nvgRestore(vg);
            const Vec center = p.plus({28, 0});
            const auto target = example ? example->target(g) : std::string_view{};
            if (!target.empty()) {
                comp::drawLcdText(vg, "Filter", center.minus({0, 5.5F}), 8.F, ink);
                comp::drawLcdText(vg, target, center.plus({0, 5.5F}), 8.F, ink);
            }
            else if (auto* q = mappedParameter(state)) {
                const auto top = state.look() == Mft::Look::Error
                                     ? std::string(state.rowLabel())
                                     : string::ellipsize(q->module->model->name, kTargetChars);
                comp::drawLcdText(vg, top, center.minus({0, 5.5F}), 8.F, ink);
                comp::drawLcdText(vg, string::ellipsize(q->getLabel(), kTargetChars),
                                  center.plus({0, 5.5F}), 8.F, ink);
            }
            else
                comp::drawLcdText(vg, state.rowLabel(), center, 8.5F, ink);
        }
    }

    static void drawAction(NVGcontext* vg,
                           int row,
                           std::string_view text,
                           bool enabled,
                           bool lit = false)
    {
        const auto p = sideRow(row).pos.plus({10, 19});
        nvgSave(vg);
        if (!enabled)
            nvgGlobalAlpha(vg, 0.5F);
        else if (lit)
            nvgGlobalAlpha(vg, static_cast<float>(0.7 + 0.3 * std::cos(system::getTime() * 4)));
        disc(vg, p, 8.5F, lit);
        comp::drawSwitchLabel(vg, text, p.x + 12, p.y, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, {});
        nvgRestore(vg);
    }

    std::string links(int position)
    {
        const auto& pad = panel_.pads[position];
        const auto& active = pad[Gesture::Turn];
        if (active.bank < 0) return active.message();
        std::string text = string::f("Position %d, bank %d", position + 1, active.bank + 1);
        for (int gesture = 0; gesture < 3; ++gesture) {
            const auto& mapping = pad.rows[gesture];
            auto* quantity = mappedParameter(mapping);
            text += string::f(
                "\n%s: %s", kGestureNames[gesture],
                quantity ? (quantity->module->model->name + " / " + quantity->getLabel()).c_str()
                         : "unassigned");
            if (mapping.look() == Mft::Look::Error || !mapping.canLearn())
                text += string::f(" (%s)", mapping.message());
        }
        if (pad.face) text += string::f("\nSwitch: %s", switchName(pad.face->switchAction));
        return text;
    }

    void networkMenu(ui::Menu* menu, Mft::Network& network)
    {
        const bool all = network.ip == mft::DisplayServer::kAllInterfaces;
        if (all) menu->addChild(createMenuLabel("All IPv4 interfaces, including public networks"));
        if (network.enabled) {
            if (!server_.error().empty()) menu->addChild(createMenuLabel(server_.error()));
            const auto hosts = all ? server_.addresses() : std::vector<std::string>{network.ip};
            for (const auto& host : hosts) {
                const auto url = server_.url(host);
                if (url.empty()) continue;
                menu->addChild(createMenuItem("Copy URL", url, [url] {
                    glfwSetClipboardString(APP->window->win, url.c_str());
                }));
            }
            menu->addChild(
                createMenuItem("Stop sharing", "", [&network] { network.enabled = false; }));
            return;
        }
        menu->addChild(
            createSubmenuItem("Host IP", network.ip, [this, &network](ui::Menu* addresses) {
                for (const auto& ip : server_.addresses()) {
                    const auto label = mft::DisplayServer::hostLabel(ip);
                    addresses->addChild(createMenuItem(label, CHECKMARK(ip == network.ip),
                                                       [&network, ip] { network.ip = ip; }));
                }
            }));
        menu->addChild(createMenuLabel("Port"));
        struct PortField : ui::TextField {
            std::string& port;
            explicit PortField(std::string& value) : port(value)
            { setText(port); }
            void onChange(const ChangeEvent& e) override
            {
                TextField::onChange(e);
                port = text;
            }
        };
        auto* port = new PortField(network.port);
        port->box.size.x = 200;
        port->placeholder =
            "Automatic (" + std::to_string(mft::DisplayServer::kDefaultPort) + " onwards)";
        menu->addChild(port);
        menu->addChild(createMenuLabel("Anyone at this address can view"));
        menu->addChild(createMenuItem("Start sharing", "", [&network] { network.enabled = true; }));
    }

    mft::Panel panel_;
    mft::DisplayServer server_;
    std::unique_ptr<MftOsdWidget> osd_;
    const std::string page_ = asset::plugin(pluginInstance, "res/mft/index.html");
    MftLearnWidget* learn_;
    MftPortWidget* input_;
    MftPortWidget* output_;
};

}  // namespace

Model* modelMft = createModel<Mft, MftWidget>("MFT");
