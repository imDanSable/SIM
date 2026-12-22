#include "Phi.hpp"

#include "../../comp/Knob.hpp"
#include "../../comp/ModeSwitch.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../helpers/ControlRate.hpp"
#include "../../helpers/DriverMenu.hpp"
#include "../../topology/ChainModuleWidget.hpp"

using ::sim_widget::kHp;
using ::sim_widget::kJackyNtxt;
using ::sim_widget::kJackySpace;
using ::sim_widget::kJackyStart;
using ::sim_widget::kModeSwitchY;

namespace {

struct PhiStepLightWidget : GrayModuleLightWidget {
    PhiStepLightWidget()
    {
        addBaseColor(SCHEME_WHITE);
        addBaseColor(SCHEME_YELLOW);
        addBaseColor(SCHEME_RED);
    }
};

struct PhiWidget : ChainModuleWidget, chain_ui::StepCountWidget {
    explicit PhiWidget(Phi* module) : ChainModuleWidget("Phi", module)
    {
        const float centre = 1.5F * kHp;
        auto* driver = createParamCentered<comp::ModeSwitch>(
            Vec(centre - (0.75F * kHp), kModeSwitchY), module, Phi::PARAM_DRIVER_MODE);
        driver->setTitle("drv.", comp::LabelSide::Top);
        addParam(driver);
        auto* hold = createParamCentered<comp::ModeSwitch>(
            Vec(centre + (0.75F * kHp), kModeSwitchY), module, Phi::PARAM_HOLD_MODE);
        hold->setTitle("hold", comp::LabelSide::Top);
        addParam(hold);

        float ypos = kJackyStart;
        auto* clock = createInputCentered<comp::Port>(Vec(centre, ypos), module, Phi::INPUT_CLOCK);
        clock->setTitle("drv.");
        addInput(clock);
        ypos += kJackyNtxt;
        auto* next = createInputCentered<comp::Port>(Vec(centre, ypos), module, Phi::INPUT_NEXT);
        next->setTitle("next");
        addInput(next);
        ypos += kJackyNtxt;
        auto* reset = createInputCentered<comp::Port>(Vec(centre, ypos), module, Phi::INPUT_RST);
        reset->setTitle("reset");
        addInput(reset);
        ypos += kJackyNtxt;
        auto* cv = createInputCentered<comp::Port>(Vec(centre, ypos), module, Phi::INPUT_CV);
        cv->setTitle("poly in");
        addInput(cv);

        const float dy = 7.01F;
        const float y = ypos + kJackySpace - (0.75F * dy);
        const float x0 = 0.75F * kHp;
        const float dx = 0.5F * kHp;
        for (int row = 0; row < 4; ++row) {
            for (int col = 0; col < 4; ++col) {
                const int index = (row * 4) + col;
                addChild(createLightCentered<SmallSimpleLight<PhiStepLightWidget>>(
                    Vec(x0 + (col * dx), y + (row * dy)), module,
                    Phi::LIGHT_STEP + (index * Phi::kStepLightColours)));
            }
        }

        ypos += 2 * kJackyNtxt;
        auto* gate = createOutputCentered<comp::Port>(Vec(centre, ypos), module, Phi::OUTPUT_GATE);
        gate->setTitle("gate");
        addOutput(gate);
        ypos += kJackyNtxt;
        auto* duration = createParamCentered<comp::SingleKnob>(Vec(centre, ypos), module,
                                                               Phi::PARAM_GATE_DURATION);
        duration->setTitle("dur.");
        addParam(duration);
        ypos += kJackyNtxt;
        auto* output = createOutputCentered<comp::Port>(Vec(centre, ypos), module, Phi::OUTPUT);
        output->setTitle("out");
        addOutput(output);
    }

    [[nodiscard]] int addressableStepCount() const override
    {
        const auto* phi = dynamic_cast<const Phi*>(module);
        return phi != nullptr ? phi->stepCount() : chain_ui::kDefaultStepCount;
    }

    void appendContextMenu(Menu* menu) override
    {
        ChainModuleWidget::appendContextMenu(menu);
        auto* phi = dynamic_cast<Phi*>(module);
        if (phi == nullptr) { return; }
        menu->addChild(new MenuSeparator);
        appendControlRateMenu(menu);
        menu->addChild(createIndexSubmenuItem(
            "Step count", {"16", "32", "48", "64"},
            [phi]() { return static_cast<std::size_t>(phi->stepCount() / 16 - 1); },
            [phi](std::size_t index) { phi->setStepCount((static_cast<int>(index) + 1) * 16); }));
        appendDriverMenu(menu, phi, phi->driverMode() == Phi::DriverMode::Phasor);
    }
};

}  // namespace

Model* modelPhi = createModel<Phi, PhiWidget>("Phi");
