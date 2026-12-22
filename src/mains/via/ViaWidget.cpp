#include "Via.hpp"

#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../helpers/ControlRate.hpp"
#include "../../topology/ChainModuleWidget.hpp"

using ::sim_widget::kHp;
using ::sim_widget::kIoFirstY;
using ::sim_widget::kIoLastY;
using ::sim_widget::kIoMiddleY;

namespace {

struct ViaWidget : ChainModuleWidget {
    explicit ViaWidget(Via* module) : ChainModuleWidget("Via", module)
    {
        auto* input = createInputCentered<comp::Port>(Vec(kHp, kIoFirstY), module, Via::INPUT);
        input->setTitle("in");
        addInput(input);
        auto* trigger =
            createInputCentered<comp::Port>(Vec(kHp, kIoMiddleY), module, Via::INPUT_CLK);
        trigger->setTitle("trig");
        addInput(trigger);
        auto* output = createOutputCentered<comp::Port>(Vec(kHp, kIoLastY), module, Via::OUTPUT);
        output->setTitle("out");
        addOutput(output);
    }

    void appendContextMenu(Menu* menu) override
    {
        ChainModuleWidget::appendContextMenu(menu);
        menu->addChild(new MenuSeparator);
        appendControlRateMenu(menu);
    }
};

}  // namespace

Model* modelVia = createModel<Via, ViaWidget>("Via");
