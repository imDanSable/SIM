#include "Snap.hpp"

#include "../../comp/LcdRatio.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/ResetStrength.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../helpers/ControlRate.hpp"
#include "../../theme/ThemedModuleWidget.hpp"

#include <string_view>

namespace {

struct SnapWidget : ThemedModuleWidget {
    explicit SnapWidget(Snap* module) : ThemedModuleWidget("Snap")
    {
        setModule(module);

        using sim_widget::kHp;
        using sim_widget::kJackySpace;
        using sim_widget::kJackyStart;
        using sim_widget::kRatioLcdGap;
        auto* clock =
            createInputCentered<comp::Port>(Vec(kHp, kJackyStart), module, Snap::INPUT_CLOCK);
        clock->setTitle("clock");
        addInput(clock);
        auto* in =
            createInputCentered<comp::Port>(Vec(3.0F * kHp, kJackyStart), module, Snap::INPUT_IN);
        in->setTitle("trig");
        addInput(in);

        const float onY = comp::addResetStrength(this, Snap::INPUT_RESET, Snap::PARAM_RESET_BUTTON,
                                                 Snap::LIGHT_RESET, Snap::PARAM_STRENGTH,
                                                 Snap::INPUT_STRENGTH_CV) +
                          kRatioLcdGap;
        comp::addRatioLcd(this, onY, "gate on", Snap::PARAM_ON_NUM, Snap::PARAM_ON_DEN,
                          Snap::INPUT_ON_NUM_CV, Snap::INPUT_ON_DEN_CV);
        const float lengthY = onY + kJackySpace + kRatioLcdGap;
        comp::addRatioLcd(this, lengthY, "duration", Snap::PARAM_LENGTH_NUM, Snap::PARAM_LENGTH_DEN,
                          Snap::INPUT_LENGTH_NUM_CV, Snap::INPUT_LENGTH_DEN_CV);

        auto* out = createOutputCentered<comp::Port>(Vec(3.0F * kHp, sim_widget::kOutputBadgeY),
                                                     module, Snap::OUTPUT_OUT);
        out->setTitle("gate\nout", comp::Port::TitlePosition::Left);
        addOutput(out);
    }

    void appendContextMenu(Menu* menu) override
    {
        ThemedModuleWidget::appendContextMenu(menu);
        auto* snap = dynamic_cast<Snap*>(module);
        if (snap == nullptr) { return; }
        menu->addChild(new MenuSeparator);
        appendControlRateMenu(menu);
        menu->addChild(createIndexSubmenuItem(
            "Duration measured from", {"Gate start", "Clock"},
            [snap] { return static_cast<size_t>(snap->lengthMode()); },
            [snap](size_t mode) { snap->setLengthMode(static_cast<snap::LengthMode>(mode)); }));
    }
};

}  // namespace

Model* modelSnap = createModel<Snap, SnapWidget>("Snap");
