#include "OutX.hpp"

#include "../../comp/ColumnHeader.hpp"
#include "../../comp/ModeSwitch.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/Segment.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../topology/ChainModuleWidget.hpp"

using ::sim_widget::kHp;
using ::sim_widget::kJackySpace;
using ::sim_widget::kJackyStart;
using ::sim_widget::kModeSwitchY;

namespace {

struct OutXWidget : ChainModuleWidget {
    explicit OutXWidget(OutX* module) : ChainModuleWidget("OutX", module), outx_(module)
    {
        auto* nrmld = createParamCentered<comp::ModeSwitch>(Vec(kHp, kModeSwitchY), module,
                                                            OutX::PARAM_NORMALLED);
        nrmld->setTitle("nrm.", comp::LabelSide::Top);
        addParam(nrmld);
        auto* cut = createParamCentered<comp::ModeSwitch>(Vec(3 * kHp, kModeSwitchY), module,
                                                          OutX::PARAM_CUT);
        cut->setTitle("cut", comp::LabelSide::Top);
        addParam(cut);

        segment_ = new comp::Segment(module == nullptr);
        segment_->drawActive = false;
        segment_->box.pos = Vec(0.0F, kJackyStart);
        segment_->box.size = Vec(4.0F * kHp, kJackyStart);
        addChild(segment_);
        refreshSegment();

        addChild(new comp::ColumnHeader(1, 1.0F));
        addChild(new comp::ColumnHeader(9, 3.0F));

        float y = kJackyStart;
        for (int row = 0; row < 8; ++row) {
            addOutput(
                createOutputCentered<comp::Port>(Vec(1 * kHp, y), module, OutX::OUTPUTS + row));
            addOutput(
                createOutputCentered<comp::Port>(Vec(3 * kHp, y), module, OutX::OUTPUTS + 8 + row));
            y += kJackySpace;
        }
    }

    void step() override
    {
        ChainModuleWidget::step();
        refreshSegment();
    }

   private:
    void refreshSegment()
    {
        if (outx_ == nullptr || segment_ == nullptr) { return; }

        int length = 0;
        if (outx_->params[OutX::PARAM_NORMALLED].getValue() > 0.5F) {
            for (int port = 0; port < OutX::OUTPUTS_LEN; ++port) {
                if (outx_->outputs[OutX::OUTPUTS + port].isConnected()) { length = port + 1; }
            }
        }
        segment_->setState({.marked = helper::segmentMask(0, length, OutX::OUTPUTS_LEN)});
    }

    OutX* outx_ = nullptr;
    comp::Segment* segment_ = nullptr;
};

}  // namespace

Model* modelOutX = createModel<OutX, OutXWidget>("OutX");
