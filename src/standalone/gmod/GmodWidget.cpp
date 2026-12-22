#include "Gmod.hpp"

#include "../../comp/LcdRatio.hpp"
#include "../../comp/ModeSwitch.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/ResetStrength.hpp"
#include "../../comp/TriColorSwitch.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../theme/ThemedModuleWidget.hpp"

namespace {

struct GmodWidget : ThemedModuleWidget {
    explicit GmodWidget(Gmod* module) : ThemedModuleWidget("Gmod")
    {
        setModule(module);
        using sim_widget::kHp;
        auto* mode = createParamCentered<comp::ModeSwitch>(Vec(kHp, sim_widget::kModeSwitchY),
                                                           module, Gmod::PARAM_MODE);
        mode->setTitle("mode", comp::LabelSide::Top);
        addParam(mode);
        auto* snap = createParamCentered<comp::TriColorSwitch>(
            Vec(3.0F * kHp, sim_widget::kModeSwitchY), module, Gmod::PARAM_SNAP);
        snap->setTitle("snap", comp::LabelSide::Top);
        addParam(snap);

        using sim_widget::kJackyStart;
        auto* driver =
            createInputCentered<comp::Port>(Vec(kHp, kJackyStart), module, Gmod::INPUT_DRIVER);
        driver->setTitle("drv.");
        addInput(driver);
        auto* trigger = createInputCentered<comp::Port>(Vec(3.0F * kHp, kJackyStart), module,
                                                        Gmod::INPUT_TRIGGER);
        trigger->setTitle("trig");
        addInput(trigger);

        using sim_widget::kJackySpace;
        using sim_widget::kRatioLcdGap;
        const float lengthY =
            comp::addResetStrength(this, Gmod::INPUTS_RESET, Gmod::PARAM_RESET_BUTTON,
                                   Gmod::LIGHT_RESET, Gmod::PARAM_STRENGTH,
                                   Gmod::INPUT_STRENGTH_CV) +
            kRatioLcdGap;
        comp::addRatioLcd(this, lengthY, "duration", Gmod::PARAM_LENGTH_MUL, Gmod::PARAM_LENGTH_DIV,
                          Gmod::INPUT_LENGTH_MUL_CV, Gmod::INPUT_LENGTH_DIV_CV)
            ->ranges = Gmod::kRatioRanges;
        const float delayY = lengthY + kJackySpace + kRatioLcdGap;
        comp::addRatioLcd(this, delayY, "delay", Gmod::PARAM_DLY_MUL, Gmod::PARAM_DLY_DIV,
                          Gmod::INPUT_DLY_MUL_CV, Gmod::INPUT_DLY_DIV_CV)
            ->ranges = Gmod::kRatioRanges;

        auto* gate = createOutputCentered<comp::Port>(Vec(3.0F * kHp, sim_widget::kOutputBadgeY),
                                                      module, Gmod::OUTPUT_GATEOUT);
        gate->setTitle("gate\nout", comp::Port::TitlePosition::Left);
        addOutput(gate);
    }

    void appendContextMenu(Menu* menu) override
    {
        ThemedModuleWidget::appendContextMenu(menu);
        auto* gmod = dynamic_cast<Gmod*>(module);
        if (gmod == nullptr) { return; }
        menu->addChild(new MenuSeparator);
        menu->addChild(createBoolPtrMenuItem("Clear buffer on Trigger", "", &gmod->clearOnTrigger));
        menu->addChild(
            createBoolPtrMenuItem("Remember speed after reset", "", &gmod->rememberSpeed));
    }
};

}  // namespace

Model* modelGmod = createModel<Gmod, GmodWidget>("Gmod");
