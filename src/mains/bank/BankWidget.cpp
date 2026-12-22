#include "Bank.hpp"

#include "../../comp/ColumnHeader.hpp"
#include "../../comp/GateLatch.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/Segment.hpp"
#include "../../comp/VoltageControls.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../helpers/ControlRate.hpp"
#include "../../topology/ChainModuleWidget.hpp"

using namespace rack;

using ::sim_widget::kHp;
using ::sim_widget::kJackySpace;
using ::sim_widget::kJackyStart;
using ::sim_widget::kLowRow;

namespace {

struct BankWidget : ChainModuleWidget {
    explicit BankWidget(Bank* module) : ChainModuleWidget("Bank", module), bank_(module)
    {
        comp::addVoltageControls(*this, module, Bank::PARAM_VOLTAGE_MAGNITUDE, Bank::PARAM_BIPOLAR);

        segment_ = new comp::Segment(module == nullptr);
        segment_->drawActive = false;
        segment_->box.pos = Vec(0.0F, kJackyStart);
        segment_->box.size = Vec(4.0F * kHp, kJackyStart);
        addChild(segment_);

        addChild(new comp::ColumnHeader(1, 1.0F));
        addChild(new comp::ColumnHeader(9, 3.0F));

        float y = kJackyStart;
        for (int gate = 0; gate < 8; ++gate) {
            addParam(createLightParamCentered<comp::GateLatch>(
                Vec(kHp, y), module, Bank::PARAM_GATE + gate, Bank::LIGHT_GATE + gate));
            addParam(createLightParamCentered<comp::GateLatch>(
                Vec(3 * kHp, y), module, Bank::PARAM_GATE + 8 + gate, Bank::LIGHT_GATE + 8 + gate));
            y += kJackySpace;
        }

        auto* output = createOutputCentered<comp::Port>(Vec(3 * kHp, kLowRow + kJackySpace), module,
                                                        Bank::OUTPUT_MAIN);
        output->setTitle("out");
        addOutput(output);
    }

    void appendContextMenu(Menu* menu) override
    {
        ChainModuleWidget::appendContextMenu(menu);
        menu->addChild(new MenuSeparator);
        appendControlRateMenu(menu);
    }

    void step() override
    {
        ChainModuleWidget::step();
        if (bank_ == nullptr) { return; }
        segment_->setState({.marked = bank_->displayGates()});
    }

   private:
    Bank* bank_ = nullptr;
    comp::Segment* segment_ = nullptr;
};

}  // namespace

Model* modelBank = createModel<Bank, BankWidget>("Bank");
