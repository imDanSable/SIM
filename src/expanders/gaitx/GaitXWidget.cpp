#include "GaitX.hpp"

#include "../../comp/CurrentStepMenu.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../topology/ChainModuleWidget.hpp"

using ::sim_widget::kHp;
using ::sim_widget::kJackyNtxt;
using ::sim_widget::kJackyStart;

namespace {

struct GaitXWidget : ChainModuleWidget {
    explicit GaitXWidget(GaitX* module) : ChainModuleWidget("GaitX", module)
    {
        float y = kJackyStart;
        auto* eoc = createOutputCentered<comp::Port>(Vec(kHp, y), module, GaitX::OUTPUT_EOC);
        eoc->setTitle("eoc");
        addOutput(eoc);
        y += kJackyNtxt;
        auto* phase = createOutputCentered<comp::Port>(Vec(kHp, y), module, GaitX::OUTPUT_PHI);
        phase->setTitle("phase");
        addOutput(phase);
        y += kJackyNtxt;
        auto* step = createOutputCentered<comp::Port>(Vec(kHp, y), module, GaitX::OUTPUT_STEP);
        step->setTitle("step");
        addOutput(step);
    }

    void appendContextMenu(Menu* menu) override
    {
        ChainModuleWidget::appendContextMenu(menu);
        auto* gaitx = dynamic_cast<GaitX*>(module);
        if (gaitx == nullptr) { return; }

        comp::appendCurrentStepMenu(menu, gaitx);
    }
};

}  // namespace

Model* modelGaitX = createModel<GaitX, GaitXWidget>("GaitX");
