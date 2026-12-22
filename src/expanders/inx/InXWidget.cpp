#include "InX.hpp"

#include "../../comp/ColumnHeader.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/TriColorSwitch.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../topology/ChainModuleWidget.hpp"

using ::sim_widget::kHp;
using ::sim_widget::kJackySpace;
using ::sim_widget::kJackyStart;
using ::sim_widget::kModeSwitchY;

namespace {

struct InXWidget : ChainModuleWidget {
    explicit InXWidget(InX* module) : ChainModuleWidget("InX", module)
    {
        auto* mode = createParamCentered<comp::TriColorSwitch>(Vec(2 * kHp, kModeSwitchY), module,
                                                               InX::PARAM_MODE);
        mode->setTitle("mode", comp::LabelSide::Top);
        addParam(mode);

        addChild(new comp::ColumnHeader(1, 1.0F));
        addChild(new comp::ColumnHeader(9, 3.0F));

        float y = kJackyStart;
        for (int jack = 0; jack < 8; ++jack) {
            addInput(createInputCentered<comp::Port>(Vec(1 * kHp, y), module, InX::INPUTS + jack));
            addInput(
                createInputCentered<comp::Port>(Vec(3 * kHp, y), module, InX::INPUTS + 8 + jack));
            y += kJackySpace;
        }
    }
};

}  // namespace

Model* modelInX = createModel<InX, InXWidget>("InX");
