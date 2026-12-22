#include "Arr.hpp"
#include "LcdCells.hpp"

#include "../../comp/ColumnHeader.hpp"
#include "../../comp/Knob.hpp"
#include "../../comp/ModeSwitch.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/Segment.hpp"
#include "../../comp/VoltageControls.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../helpers/ControlRate.hpp"
#include "../../topology/ChainModuleWidget.hpp"
#include "ArrLcdSelectWidget.hpp"
#include "RelativeStepAccumulator.hpp"

#include <array>
#include <cmath>
#include <string>

using namespace rack;

namespace {

using ::sim_widget::kHp;
using ::sim_widget::kJackySpace;
using ::sim_widget::kJackyStart;
using ::sim_widget::kLowRow;

struct ArrQuantizedKnobWidget : comp::SingleKnob {
    helper::RelativeStepAccumulator stepAccum;

    void onDragMove(const DragMoveEvent& e) override
    {
        if (e.button != GLFW_MOUSE_BUTTON_LEFT) { return; }
        auto* pq = getParamQuantity();
        if (pq == nullptr) { return; }

        auto* arr = dynamic_cast<Arr*>(module);
        if (arr == nullptr || !arr->getSnapToQuant()) {
            SingleKnob::onDragMove(e);
            return;
        }

        const float before = pq->getValue();
        arr->setSnapToQuant(false);
        SingleKnob::onDragMove(e);
        const float after = pq->getValue();
        const float delta = after - before;

        pq->setValue(before);
        arr->setSnapToQuant(true);

        float avgStep = arr->averageNudgeStep();
        if (avgStep <= 0.0F) { avgStep = 1.0F; }

        const int steps = stepAccum.add(delta, avgStep);
        const int direction = (steps > 0) ? +1 : -1;
        const int count = (steps < 0) ? -steps : steps;
        for (int i = 0; i < count; ++i) {
            pq->setValue(arr->nudgeStepValue(pq->getValue(), direction));
        }
    }

    void onDragEnd(const DragEndEvent& e) override
    {
        stepAccum.clear();
        SingleKnob::onDragEnd(e);
    }

    void onHoverScroll(const HoverScrollEvent& e) override
    {
        auto* arr = dynamic_cast<Arr*>(module);
        if (arr == nullptr || !arr->getSnapToQuant()) {
            SingleKnob::onHoverScroll(e);
            return;
        }

        if (!settings::knobScroll) { return; }
        if (APP->scene->rackScroll->isScrolling()) { return; }

        auto* pq = getParamQuantity();
        if (pq == nullptr) { return; }

        const int direction = (e.scrollDelta.y > 0.0F) ? +1 : -1;
        pq->setValue(arr->nudgeStepValue(pq->getValue(), direction));
        e.consume(this);
    }
};

struct ArrSwitchHistory : history::ModuleAction {
    Arr::SwitchExactState oldState{};
    Arr::SwitchExactState newState{};

    explicit ArrSwitchHistory(const char* actionName)
    { name = actionName; }

    void undo() override
    {
        auto* module = APP->engine->getModule(moduleId);
        auto* arr = dynamic_cast<Arr*>(module);
        if (arr == nullptr) { return; }
        arr->restoreSwitchState(oldState);
    }

    void redo() override
    {
        auto* module = APP->engine->getModule(moduleId);
        auto* arr = dynamic_cast<Arr*>(module);
        if (arr == nullptr) { return; }
        arr->restoreSwitchState(newState);
    }
};

template <typename Switch>
struct ArrSwitchWidget : Switch {
    void onChange(const rack::widget::Widget::ChangeEvent& event) override
    {
        if (auto* arr = dynamic_cast<Arr*>(this->module)) { arr->adoptSwitchParams(); }
        Switch::onChange(event);
    }

    void onDragStart(const rack::widget::Widget::DragStartEvent& event) override
    {
        auto* arr = dynamic_cast<Arr*>(this->module);
        auto* pq = this->getParamQuantity();
        if (arr == nullptr || pq == nullptr || event.button != GLFW_MOUSE_BUTTON_LEFT) {
            Switch::onDragStart(event);
            return;
        }
        const int mods = APP->window->getMods() & RACK_MOD_MASK;
        if (mods != 0 && mods != RACK_MOD_CTRL) { return; }
        const auto oldState = arr->captureSwitchState();
        const float oldValue = pq->getValue();
        if (mods == RACK_MOD_CTRL) {
            pq->isMin() ? pq->setMax() : pq->setValue(std::round(oldValue) - 1.0F);
        }
        else {
            pq->isMax() ? pq->setMin() : pq->setValue(std::round(oldValue) + 1.0F);
        }
        if (pq->getValue() == oldValue) { return; }
        arr->adoptSwitchParams();
        auto* history =
            new ArrSwitchHistory(rack::string::translate("Switch.history.move").c_str());
        history->moduleId = arr->id;
        history->oldState = oldState;
        history->newState = arr->captureSwitchState();
        APP->history->push(history);
    }
};

struct ArrScaleSettingsHistory : history::ModuleAction {
    Arr::ScaleSettingsExactState oldState{};
    Arr::ScaleSettingsExactState newState{};

    explicit ArrScaleSettingsHistory(const char* actionName)
    { name = actionName; }

    void undo() override
    {
        auto* module = APP->engine->getModule(moduleId);
        auto* arr = dynamic_cast<Arr*>(module);
        if (arr == nullptr) { return; }
        arr->restoreScaleSettingsState(oldState);
    }

    void redo() override
    {
        auto* module = APP->engine->getModule(moduleId);
        auto* arr = dynamic_cast<Arr*>(module);
        if (arr == nullptr) { return; }
        arr->restoreScaleSettingsState(newState);
    }
};

struct ArrFractionSettingsHistory : history::ModuleAction {
    Arr::FractionSettingsExactState oldState{};
    Arr::FractionSettingsExactState newState{};

    explicit ArrFractionSettingsHistory(const char* actionName)
    { name = actionName; }

    void undo() override
    {
        auto* module = APP->engine->getModule(moduleId);
        auto* arr = dynamic_cast<Arr*>(module);
        if (arr == nullptr) { return; }
        arr->restoreFractionSettingsState(oldState);
    }

    void redo() override
    {
        auto* module = APP->engine->getModule(moduleId);
        auto* arr = dynamic_cast<Arr*>(module);
        if (arr == nullptr) { return; }
        arr->restoreFractionSettingsState(newState);
    }
};

void pushScaleSettingsHistory(Arr* arr,
                              const Arr::ScaleSettingsExactState& oldState,
                              const char* actionName)
{
    if (arr == nullptr) { return; }
    const auto newState = arr->captureScaleSettingsState();
    if (oldState.scaleType == newState.scaleType && oldState.rootNote == newState.rootNote) {
        return;
    }
    auto* history = new ArrScaleSettingsHistory(actionName);
    history->moduleId = arr->id;
    history->oldState = oldState;
    history->newState = newState;
    APP->history->push(history);
}

void pushFractionSettingsHistory(Arr* arr,
                                 const Arr::FractionSettingsExactState& oldState,
                                 const char* actionName)
{
    if (arr == nullptr) { return; }
    const auto newState = arr->captureFractionSettingsState();
    if (oldState.numerator == newState.numerator && oldState.denominator == newState.denominator) {
        return;
    }
    auto* history = new ArrFractionSettingsHistory(actionName);
    history->moduleId = arr->id;
    history->oldState = oldState;
    history->newState = newState;
    APP->history->push(history);
}

void applyFamily(Arr* arr, int family)
{
    const auto oldState = arr->captureSwitchState();
    if (static_cast<int>(oldState.family) == family) { return; }
    arr->setQuantizeFamily(static_cast<arr::QuantizeFamily>(family));
    auto* history = new ArrSwitchHistory("change quantize family");
    history->moduleId = arr->id;
    history->oldState = oldState;
    history->newState = arr->captureSwitchState();
    APP->history->push(history);
}

void configureFamilyCell(comp::ArrLcdSelectWidget& cell, Arr* arr)
{
    static constexpr std::array<const char*, 4> kShort{"OFF", "SCALE", "FRAC", "RANGED"};
    static constexpr std::array<const char*, 4> kFull{"Off", "Scale", "Fraction",
                                                      "Ranged fraction"};
    cell.count = []() { return 4; };
    cell.label = [](int i) { return std::string(kFull[static_cast<std::size_t>(i)]); };
    cell.shortLabel = [](int i) { return std::string(kShort[static_cast<std::size_t>(i)]); };
    cell.index = [arr]() {
        return arr != nullptr ? static_cast<int>(arr->getQuantizeFamily()) : 1;
    };
    cell.select = [arr](int i) {
        if (arr != nullptr) { applyFamily(arr, i); }
    };
    cell.tooltip = [arr]() -> std::string {
        if (arr == nullptr) { return ""; }
        const auto family = static_cast<std::size_t>(arr->getQuantizeFamily());
        return std::string("Quantize: ") + kFull[family];
    };
}

int currentOption(Arr* arr, arr::lcd::Role role, arr::lcd::Cell cell)
{
    if (arr == nullptr) {
        return cell == arr::lcd::Cell::TypeNumerator
                   ? arr::scaleTypeIndex(arr::QuantTo::ChromaticNotes)
                   : 0;
    }
    switch (role) {
        case arr::lcd::Role::Off: return 0;
        case arr::lcd::Role::Scale:
            return cell == arr::lcd::Cell::TypeNumerator ? arr::scaleTypeIndex(arr->getScaleType())
                                                         : arr->getRootNote();
        case arr::lcd::Role::Fraction:
            return (cell == arr::lcd::Cell::TypeNumerator ? arr->getNumerator()
                                                          : arr->getDenominator()) -
                   1;
    }
    return 0;
}

void applyOption(Arr* arr, arr::lcd::Role role, arr::lcd::Cell cell, int i)
{
    if (i < 0 || i >= arr::lcd::optionCount(role, cell)) { return; }
    switch (role) {
        case arr::lcd::Role::Off: return;
        case arr::lcd::Role::Scale: {
            const auto oldState = arr->captureScaleSettingsState();
            if (cell == arr::lcd::Cell::TypeNumerator) {
                arr->setScaleType(arr::kScaleTypes[static_cast<std::size_t>(i)]);
                pushScaleSettingsHistory(arr, oldState, "change scale type");
            }
            else {
                arr->setRootNote(i);
                pushScaleSettingsHistory(arr, oldState, "change root note");
            }
            return;
        }
        case arr::lcd::Role::Fraction: {
            const auto oldState = arr->captureFractionSettingsState();
            if (cell == arr::lcd::Cell::TypeNumerator) {
                arr->setNumerator(i + 1);
                pushFractionSettingsHistory(arr, oldState, "change numerator");
            }
            else {
                arr->setDenominator(i + 1);
                pushFractionSettingsHistory(arr, oldState, "change denominator");
            }
            return;
        }
    }
}

void configureRoleCell(comp::ArrLcdSelectWidget& cell, Arr* arr, arr::lcd::Cell kind)
{
    const auto role = [arr]() {
        return arr != nullptr ? arr::lcd::roleFor(arr->getQuantizeFamily()) : arr::lcd::Role::Scale;
    };
    cell.count = [role, kind]() { return arr::lcd::optionCount(role(), kind); };
    cell.label = [role, kind](int i) { return arr::lcd::optionLabel(role(), kind, i); };
    cell.shortLabel = [role, kind](int i) { return arr::lcd::cellText(role(), kind, i); };
    cell.title = [role, kind]() { return std::string(arr::lcd::title(role(), kind)); };
    cell.index = [arr, role, kind]() { return currentOption(arr, role(), kind); };
    cell.select = [arr, role, kind](int i) { applyOption(arr, role(), kind, i); };
    cell.tooltip = [arr, role, kind]() -> std::string {
        const auto activeRole = role();
        const bool typeNumerator = kind == arr::lcd::Cell::TypeNumerator;
        if (activeRole == arr::lcd::Role::Off) {
            return typeNumerator ? "Scale type / numerator" : "Root note / denominator";
        }
        const char* prefix = activeRole == arr::lcd::Role::Scale
                                 ? (typeNumerator ? "Scale type: " : "Root note: ")
                                 : (typeNumerator ? "Numerator: " : "Denominator: ");
        return prefix +
               arr::lcd::optionLabel(activeRole, kind, currentOption(arr, activeRole, kind));
    };
}

struct ArrWidget : ChainModuleWidget {
    explicit ArrWidget(Arr* module) : ChainModuleWidget("Arr", module), arr_(module)
    {
        constexpr float kStackW = comp::kLcdWideWidth;
        constexpr float kStackX = 2.0F * kHp - (kStackW / 2.0F);
        constexpr float kCellH = comp::kLcdHeight;
        constexpr float kFamilyY = 37.0F;
        constexpr float kRoleY = 58.0F;
        constexpr float kTypeW = 30.0F;
        const auto addCell = [this, module](float x, float width, float centreY, auto configure) {
            auto* cell = new comp::ArrLcdSelectWidget;
            cell->box = comp::lcdBox(Vec(x + (width / 2.0F), centreY), Vec(width, kCellH));
            configure(*cell, module);
            addChild(cell);
        };
        addCell(kStackX, kStackW, kFamilyY, configureFamilyCell);
        addCell(kStackX, kTypeW, kRoleY, [](comp::ArrLcdSelectWidget& cell, Arr* arr) {
            configureRoleCell(cell, arr, arr::lcd::Cell::TypeNumerator);
        });
        addCell(kStackX + kTypeW, kStackW - kTypeW, kRoleY,
                [](comp::ArrLcdSelectWidget& cell, Arr* arr) {
                    configureRoleCell(cell, arr, arr::lcd::Cell::RootDenominator);
                });

        segment_ = new comp::Segment(module == nullptr);
        segment_->drawActive = false;
        segment_->box.pos = Vec(0.0F, kJackyStart);
        segment_->box.size = Vec(4.0F * kHp, kJackyStart);
        addChild(segment_);

        addChild(new comp::ColumnHeader(1, 1.0F));
        addChild(new comp::ColumnHeader(9, 3.0F));

        float y = kJackyStart;
        for (int j = 0; j < 8; ++j) {
            addParam(createParamCentered<ArrQuantizedKnobWidget>(Vec(1 * kHp, y), module,
                                                                 Arr::PARAM_KNOB + (0 * 8) + j));
            addParam(createParamCentered<ArrQuantizedKnobWidget>(Vec(3 * kHp, y), module,
                                                                 Arr::PARAM_KNOB + (1 * 8) + j));
            y += kJackySpace;
        }

        comp::addVoltageControls<ArrSwitchWidget<comp::FiveSwitch>,
                                 ArrSwitchWidget<comp::RoundModeSwitch>>(
            *this, module, Arr::PARAM_VOLTAGE_MAGNITUDE, Arr::PARAM_BIPOLAR);

        auto* output = createOutputCentered<comp::Port>(Vec(3 * kHp, kLowRow + kJackySpace), module,
                                                        Arr::OUTPUT_MAIN);
        output->setTitle("out");
        addOutput(output);
    }

    void appendContextMenu(Menu* menu) override
    {
        ChainModuleWidget::appendContextMenu(menu);
        if (arr_ == nullptr) { return; }
        menu->addChild(new MenuSeparator);
        appendControlRateMenu(menu);
        menu->addChild(createCheckMenuItem(
            "Snap to quantized values", "", [this]() { return arr_->getSnapToQuant(); },
            [this]() {
                const float oldValue = arr_->params[Arr::PARAM_SNAP_TO_QUANT].getValue();
                arr_->setSnapToQuant(!arr_->getSnapToQuant());
                const float newValue = arr_->params[Arr::PARAM_SNAP_TO_QUANT].getValue();
                if (oldValue == newValue) { return; }
                auto* history = new rack::history::ParamChange;
                history->name = "change snap to quantized values";
                history->moduleId = arr_->id;
                history->paramId = Arr::PARAM_SNAP_TO_QUANT;
                history->oldValue = oldValue;
                history->newValue = newValue;
                APP->history->push(history);
            }));
    }

    void step() override
    {
        ChainModuleWidget::step();
        if (arr_ == nullptr) { return; }
        arr_->adoptSwitchParams();
        if (segment_ != nullptr) { segment_->setState({.marked = arr_->displayKnobs()}); }
    }

   private:
    Arr* arr_ = nullptr;
    comp::Segment* segment_ = nullptr;
};

}  // namespace

Model* modelArr = createModel<Arr, ArrWidget>("Arr");
