#include "DisplayServer.hpp"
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
constexpr float kRadius = 23.5F;
const Rect kBanks{{51, 65}, {240, 17}};
const Rect kStatus{{8, 87}, {283, 17}};
const Rect kInspector{{228, 109}, {63, 96}};

const Rect kRefresh{{274, 36}, {17, 17}};
const Rect kIssues{{kStatus.pos.x + kStatus.size.x - 64, kStatus.pos.y}, {64, kStatus.size.y}};

Rect bankCell(int bank)
{
    const float w = kBanks.size.x / Mft::kBanks;
    return {kBanks.pos.plus({w * bank, 0}), {w, kBanks.size.y}};
}

Rect inspectorRow(Gesture gesture)
{
    const float h = kInspector.size.y / mft::kGestures.size();
    return {kInspector.pos.plus({0, h * static_cast<int>(gesture)}), {kInspector.size.x, h}};
}

Vec cellCentre(int position)
{ return {33.5F + 54.F * (position % 4), 137.5F + 61.5F * (position / 4)}; }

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
    for (int position = 0; position < Mft::kPositions; ++position) {
        const auto& example = kPreviewPads[position];
        auto& pad = panel.pads[position];
        pad.face = mft::ControlFace{example.action, example.color, 64, example.detent};
        pad.rows.fill({.state = Mft::State::Ready, .bank = 1, .bankCount = Mft::kBanks});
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

void disc(NVGcontext* vg, Vec p, float radius, bool lit = false)
{
    nvgBeginPath(vg);
    nvgCircle(vg, p.x, p.y + 1.F, radius);
    nvgFillColor(vg, nvgRGBA(0, 0, 0, 120));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgCircle(vg, p.x, p.y, radius);
    if (lit)
        nvgFillColor(vg, palette::rgb(palette::switchGlowYellow));
    else
        nvgFillPaint(vg, nvgLinearGradient(vg, p.x, p.y - radius, p.x, p.y + radius,
                                           nvgRGB(66, 66, 73), nvgRGB(24, 24, 27)));
    nvgFill(vg);
    nvgStrokeWidth(vg, 1.3F);
    nvgStrokeColor(vg, nvgRGB(15, 15, 17));
    nvgStroke(vg);
}

void glyph(NVGcontext* vg, Vec p, Gesture gesture, NVGcolor ink, float scale, bool hollow = false)
{
    nvgSave(vg);
    nvgTranslate(vg, p.x, p.y);
    nvgScale(vg, scale, scale);
    nvgStrokeWidth(vg, 1.5F);
    nvgLineJoin(vg, NVG_ROUND);
    nvgStrokeColor(vg, ink);
    nvgBeginPath(vg);
    switch (gesture) {
        case Gesture::Turn:
            nvgArc(vg, 0, 0, 5, -0.1F, 5.45F, NVG_CW);
            nvgMoveTo(vg, -0.6F, -3.2F);
            nvgLineTo(vg, 3.7F, -3.2F);
            nvgLineTo(vg, 3.7F, -7.5F);
            break;
        case Gesture::Shifted:
            nvgMoveTo(vg, -2, 5);
            nvgLineTo(vg, -2, -1);
            nvgLineTo(vg, -5, -1);
            nvgLineTo(vg, 0, -6);
            nvgLineTo(vg, 5, -1);
            nvgLineTo(vg, 2, -1);
            nvgLineTo(vg, 2, 5);
            nvgClosePath(vg);
            break;
        case Gesture::Press:
            nvgCircle(vg, 0, 0, 3.7F);
            if (!hollow) {
                nvgFillColor(vg, ink);
                nvgFill(vg);
            }
            break;
    }
    nvgStroke(vg);
    nvgRestore(vg);
}

void drawCell(NVGcontext* vg,
              const mft::Pad& pad,
              int position,
              bool selected,
              Gesture gesture,
              const PreviewPad* example)
{
    const auto p = cellCentre(position);
    const auto& face = pad.face;
    disc(vg, p, kRadius);
    if (selected) {
        nvgBeginPath(vg);
        nvgCircle(vg, p.x, p.y, kRadius + 2);
        nvgStrokeWidth(vg, 1.5F);
        nvgStrokeColor(vg, selection());
        nvgStroke(vg);
    }
    bar(vg, p, 1, 2 * kRadius, nvgRGB(20, 20, 22));
    const auto right = pad.secondary();
    for (bool secondary : {false, true}) {
        const Vec center = p.plus({secondary ? 10.F : -10.F, 0});
        if (secondary && !right) {
            bar(vg, center, 7, 1.5F, palette::rgb(palette::Color::silver));
            continue;
        }
        const auto g = secondary ? *right : Gesture::Turn;
        const auto& status = pad[g];
        const auto look = example && !example->target(g).empty() ? Mft::Look::Good : status.look();
        if (look == Mft::Look::Error)
            comp::drawLcdText(vg, "!", center, 15.F, warning(ThemeId::Dark));
        else {
            const auto ink = look == Mft::Look::Good ? nvgRGB(255, 202, 115)
                             : status.canLearn()     ? nvgRGB(201, 201, 211)
                                                     : nvgRGB(116, 116, 124);
            glyph(vg, center, g, ink, 1.F, look == Mft::Look::Off);
        }
        if (selected && gesture == g)
            bar(vg, center.plus({0, 10}), 8, 1.6F, palette::rgb(palette::cvIndicator));
    }
    if (!face) return;
    const auto rgb = mft::kKnobColors[face->knobColor];
    bar(vg, p.plus({0, 17}), 18, 3,
        nvgRGB((rgb >> 8) * 17, ((rgb >> 4) & 15) * 17, (rgb & 15) * 17));
    if (face->hasDetent) {
        const float blue = face->detentColor / 127.F;
        bar(vg, p.minus({0, 18}), 4, 6, nvgRGB(12, 12, 16));
        bar(vg, p.minus({0, 18}), 3, 5, nvgRGBf(1.F - blue, 0, blue));
    }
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

ParamWidget* controlAt(Widget* target)
{
    if (!target) return nullptr;
    if (auto* param = dynamic_cast<ParamWidget*>(target)) return param;
    return target->getAncestorOfType<ParamWidget>();
}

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
            auto* param = controlAt(context.target);
            if (param)
                e.consume(learn->keepLearningAfter(*param) ? learn : nullptr);
            else if (context.target == learn)
                e.consume(nullptr);
        }
    };
    ClickLayer* layer = nullptr;

    void onSelect(const SelectEvent& e) override
    {
        auto* m = getAncestorOfType<ModuleWidget>()->getModule<Mft>();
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

    bool keepLearningAfter(ParamWidget& param)
    {
        auto* m = getAncestorOfType<ModuleWidget>()->getModule<Mft>();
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
};

struct MftBankButtonWidget : widget::OpaqueWidget {
    explicit MftBankButtonWidget(int bank) : bank(bank)
    { box = bankCell(bank); }

    void onButton(const ButtonEvent& e) override
    {
        OpaqueWidget::onButton(e);
        if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        auto* m = getAncestorOfType<ModuleWidget>()->getModule<Mft>();
        if (m && m->selectBank(bank)) return;
        if (auto* learn = dynamic_cast<MftLearnWidget*>(APP->event->getSelectedWidget()))
            e.consume(learn);
    }

    int bank;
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

struct MftWidget : ThemedModuleWidget {
    explicit MftWidget(Mft* module) : ThemedModuleWidget("MFT")
    {
        setModule(module);
        addChild(learn_ = new MftLearnWidget);
        for (int i = 0; i < Mft::kPositions; ++i) {
            const auto p = cellCentre(i);
            for (bool right : {false, true}) {
                const Vec start = p.minus({right ? 0.F : kRadius, kRadius});
                addChild(new MftButtonWidget(
                    {start, {kRadius, 2 * kRadius}},
                    [this, i, right] {
                        select(i, panel_.pads[i].gestureForHalf(right, learn_->gesture));
                    },
                    [this, i] { return links(i); }));
            }
        }
        for (const auto g : mft::kGestures) {
            addChild(new MftButtonWidget(
                inspectorRow(g), [this, g] { select(learn_->position, g); },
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
        for (int bank = 0; bank < Mft::kBanks; ++bank)
            addChild(new MftBankButtonWidget(bank));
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
            options->addChild(createBoolPtrMenuItem("Units", "", &m->display.units));
            options->addChild(
                createBoolPtrMenuItem("Press and shift values", "", &m->display.secondaryValues));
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
            options->addChild(createSubmenuItem(
                "Network",
                !m->network.enabled                                   ? "Off"
                : !server_.error().empty()                            ? "Retrying"
                : m->network.ip == mft::DisplayServer::kAllInterfaces ? "All IPv4 interfaces"
                                                                      : server_.url(),
                [this, m](ui::Menu* menu) { networkMenu(menu, m->network); }));
        }));
        const auto status = m->status();
        const int position = learn_->position;
        const auto gesture = learn_->gesture;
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
        if (!status.bankCount) return;
        std::vector<std::string> banks;
        for (int i = 1; i <= status.bankCount; ++i)
            banks.push_back(std::to_string(i));
        menu->addChild(createIndexSubmenuItem(
            "Bank", banks, [m] { return m->status().bank; },
            [m](size_t bank) { m->selectBank(bank); }));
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
        m->readPanel(panel_);
        auto* in = m->input().getDevice();
        auto* out = m->output().getDevice();
        input_->label = in ? string::ellipsize(in->getName(), kPortChars) : "Select input";
        output_->label = out ? string::ellipsize(out->getName(), kPortChars) : "Select output";
        if (learn_->layer && !selectedStatus().canLearn(learn_->bankVisit))
            APP->event->setSelectedWidget(nullptr);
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
        glyph(vg, kRefresh.getCenter(), Gesture::Turn,
              Mft::readLook(status.state) == Mft::Look::Error ? warning(ThemeId::Dark)
                                                              : nvgRGB(248, 248, 248),
              0.83F);
        lcd(vg, kBanks);
        for (int bank = 0; bank < Mft::kBanks; ++bank) {
            const auto cell = bankCell(bank);
            const Vec p = cell.getCenter();
            const bool active = bank == status.bank;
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
                             : bank < status.bankCount
                                 ? selection()
                                 : palette::rgb(palette::panelText.forTheme(currentTheme()), 95);
            comp::drawLcdText(vg, std::to_string(bank + 1), p, 10.5F, ink);
        }
        drawStatus(vg, m, status);
        for (int i = 0; i < Mft::kPositions; ++i)
            drawCell(vg, panel_.pads[i], i, i == learn_->position, learn_->gesture,
                     m ? nullptr : &kPreviewPads[i]);
        const auto* example = m ? nullptr : &kPreviewPads[learn_->position];
        drawInspector(vg, panel_.pads[learn_->position], example);
        const bool learning = learn_->layer != nullptr;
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
            const auto* param = controlAt(APP->event->getHoveredWidget());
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
        for (auto g : mft::kGestures) {
            const auto& state = pad[g];
            const auto row = inspectorRow(g);
            const Vec p{row.pos.x + 10, row.getCenter().y};
            if (g != Gesture::Turn)
                bar(vg, {row.getCenter().x, row.pos.y}, row.size.x - 1, 0.6F,
                    palette::rgb(palette::lcdOutline));
            const bool selected = learn_->gesture == g;
            if (selected) bar(vg, p.minus({8, 0}), 2, row.size.y - 2, selection());
            const auto ink = state.look() == Mft::Look::Error ? warning(currentTheme())
                             : selected ? accent()
                                        : palette::rgb(palette::panelText.forTheme(currentTheme()),
                                                       state.canLearn() || state.saved ? 255 : 125);
            glyph(vg, p, g, ink, 0.76F);
            const Vec center = p.plus({29, 0});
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
        const auto& face = pad.face;
        if (!face) return;
        constexpr std::array kActions{"CC hold",      "CC toggle", "Note hold",   "Note toggle",
                                      "Reset",        "Inv reset", "Fine adjust", "Shift hold",
                                      "Shift toggle", "Program",   "Disabled",    "MCU button"};
        const auto i = static_cast<size_t>(face->switchAction);
        comp::drawLcdText(vg, i < kActions.size() ? kActions[i] : "Unsupported", {259.5F, 215},
                          8.5F);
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
    const std::string page_ = asset::plugin(pluginInstance, "res/mft/index.html");
    MftLearnWidget* learn_;
    MftPortWidget* input_;
    MftPortWidget* output_;
};

}  // namespace

Model* modelMft = createModel<Mft, MftWidget>("MFT");
