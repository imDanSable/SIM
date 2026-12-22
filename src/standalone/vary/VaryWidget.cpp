#include "Vary.hpp"

#include "../../comp/ColumnHeader.hpp"
#include "../../comp/Knob.hpp"
#include "../../comp/LcdParam.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../helpers/ControlRate.hpp"
#include "../../theme/ThemedModuleWidget.hpp"

#include <string>
#include <string_view>

namespace {

constexpr float kLeft = 15.0F;
constexpr float kRight = 45.0F;
constexpr float kThirdLeft = 10.0F;
constexpr float kThirdMid = 30.0F;
constexpr float kThirdRight = 50.0F;
constexpr float kRowCentreHp = 2.0F;
constexpr float kRowSpace = sim_widget::kJackyNtxt;
constexpr float kJacksY = sim_widget::kJackyStart - kRowSpace;

struct VaryTempoKnobWidget : comp::SingleKnob {
    void onHoverScroll(const HoverScrollEvent& e) override
    {
        auto* quantity = getParamQuantity();
        const float before = quantity == nullptr ? 0.0F : quantity->getDisplayValue();
        comp::SingleKnob::onHoverScroll(e);
        if (quantity == nullptr || !e.isConsumed() || e.scrollDelta.y == 0.0F) { return; }
        quantity->setDisplayValue(
            Vary::wheelBpm(before, quantity->getDisplayValue(), e.scrollDelta.y));
    }
};

struct VaryWidget : ThemedModuleWidget {
    explicit VaryWidget(Vary* module) : ThemedModuleWidget("Vary")
    {
        setModule(module);
        addInputPort(kLeft, kJacksY, Vary::INPUT_TRIGGER, "trig");
        addInputPort(kRight, kJacksY, Vary::INPUT_RESET, "reset");
        float y = sim_widget::kJackyStart;
        addKnob<VaryTempoKnobWidget>(kThirdLeft, y, Vary::PARAM_TEMPO, "bpm");
        addKnob<comp::SingleKnob>(kThirdMid, y, Vary::PARAM_MIN, "min");
        addKnob<comp::SingleKnob>(kThirdRight, y, Vary::PARAM_MAX, "max");
        const auto addRow = [&](const widget::Widget* control, int input, std::string_view title) {
            addInputPort(kRight, y, input, {});
            addChild(new comp::ColumnHeader(std::string(title), kRowCentreHp, *control));
        };
        const auto addKnobRow = [&](int param, int input, std::string_view title) {
            addRow(addKnob(kLeft, y += kRowSpace, param), input, title);
        };
        addKnobRow(Vary::PARAM_CHANGES, Vary::INPUT_CHANGES_CV, "changes");
        addKnobRow(Vary::PARAM_JUMP, Vary::INPUT_JUMP_CV, "jump");
        addKnobRow(Vary::PARAM_INERTIA, Vary::INPUT_INERTIA_CV, "inertia");
        addKnobRow(Vary::PARAM_GLIDE, Vary::INPUT_GLIDE_CV, "glide");
        const auto addCount = [&](int param, int input, std::string_view title) {
            auto* cell = addCell(kLeft, y += kRowSpace, param);
            if (const Vary* vary = module) {
                cell->cvSource = [vary, input](int, float value) {
                    return vary->shownCount(input, value);
                };
            }
            addRow(cell, input, title);
        };
        addCount(Vary::PARAM_STEPS, Vary::INPUT_STEPS_CV, "steps");
        addCount(Vary::PARAM_CHANNELS, Vary::INPUT_CHANNELS_CV, "chn.");
        addOutputPort(kLeft, y += kRowSpace, Vary::OUTPUT_TRIG, "trig");
        addOutputPort(kRight, y, Vary::OUTPUT_MAIN, "out");
    }

    void appendContextMenu(Menu* menu) override
    {
        ThemedModuleWidget::appendContextMenu(menu);
        menu->addChild(new MenuSeparator);
        appendControlRateMenu(menu);
    }

   private:
    comp::LcdParam* addCell(float x, float y, int param)
    {
        auto* cell = createParam<comp::LcdParam>(Vec(), module, param);
        cell->box = comp::lcdBox(Vec(x, y), Vec(comp::kLcdCellWidth, comp::kLcdHeight));
        addParam(cell);
        return cell;
    }

    template <typename KnobT = comp::Knob>
    KnobT* addKnob(float x, float y, int param, std::string_view title = {})
    {
        auto* knob = createParamCentered<KnobT>(Vec(x, y), module, param);
        knob->setTitle(title);
        addParam(knob);
        return knob;
    }

    void addInputPort(float x, float y, int input, std::string_view title)
    {
        auto* port = createInputCentered<comp::Port>(Vec(x, y), module, input);
        port->setTitle(title);
        addInput(port);
    }

    void addOutputPort(float x, float y, int output, std::string_view title)
    {
        auto* port = createOutputCentered<comp::Port>(Vec(x, y), module, output);
        port->setTitle(title);
        addOutput(port);
    }
};

}  // namespace

Model* modelVary = createModel<Vary, VaryWidget>("Vary");
