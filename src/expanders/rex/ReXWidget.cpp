#include "ReX.hpp"

#include "../../comp/Knob.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../helpers/Changed.hpp"
#include "../../topology/ChainModuleWidget.hpp"
#include "../../topology/StepCountWidget.hpp"

using ::sim_widget::kHp;
using ::sim_widget::kJackyNtxt;
using ::sim_widget::kJackySpace;
using ::sim_widget::kJackyStart;

namespace {

struct ReXGateKnobWidget : comp::Knob {
    void onChange(const ChangeEvent& event) override
    {
        float angle = (minAngle + maxAngle) * 0.5F;
        if (auto* quantity = getParamQuantity(); quantity != nullptr) {
            angle = rack::math::rescale(pointedValue(*quantity), 0.0F, 1.0F, minAngle, maxAngle);
        }
        tw->identity();
        const auto center = sw->box.getCenter();
        tw->translate(center);
        tw->rotate(angle);
        tw->translate(center.neg());
        fb->setDirty();
        rack::app::Knob::onChange(event);
        noteControlChange(module);
    }

    void onDragEnd(const DragEndEvent& event) override
    {
        if (auto* quantity = getParamQuantity(); quantity != nullptr) {
            quantity->setDisplayValue(quantity->getDisplayValue());
        }
        comp::Knob::onDragEnd(event);
    }

   protected:
    float pointedValue(rack::engine::ParamQuantity& quantity) override
    { return static_cast<ReXGateQuantity&>(quantity).pointed(); }
};

struct ReXWidget : ChainModuleWidget {
    explicit ReXWidget(ReX* module) : ChainModuleWidget("ReX", module)
    {
        const float center = 1.F * kHp;
        const float portSpacing = mm2px(7.0F);
        const float extraPortsGap = mm2px(2.0F);
        const float sectionSpacing =
            kJackySpace + 2.0F * portSpacing + extraPortsGap + kJackyNtxt + mm2px(5.0F);
        float y = kJackyStart;

        startKnob_ =
            createParamCentered<ReXGateKnobWidget>(Vec(center, y), module, ReX::PARAM_START);
        startKnob_->setTitle("start");
        addParam(startKnob_);
        addInput(createInputCentered<comp::Port>(Vec(center, y + kJackySpace), module,
                                                 ReX::INPUT_START));

        y += sectionSpacing;
        lengthKnob_ =
            createParamCentered<ReXGateKnobWidget>(Vec(center, y), module, ReX::PARAM_LENGTH);
        lengthKnob_->setTitle("length");
        addParam(lengthKnob_);
        addInput(createInputCentered<comp::Port>(Vec(center, y + kJackySpace), module,
                                                 ReX::INPUT_LENGTH));

        const float firstExtraY = kJackyStart + kJackySpace + extraPortsGap + portSpacing;
        const float plusX = center + mm2px(1.0F);
        const float minusX = center - mm2px(1.0F);
        addInput(createInputCentered<comp::Port>(Vec(plusX, firstExtraY), module,
                                                 ReX::INPUT_START_PLUS));
        addInput(createInputCentered<comp::Port>(Vec(minusX, firstExtraY + portSpacing), module,
                                                 ReX::INPUT_START_MINUS));
        addInput(createInputCentered<comp::Port>(Vec(plusX, firstExtraY + sectionSpacing), module,
                                                 ReX::INPUT_LENGTH_PLUS));
        addInput(
            createInputCentered<comp::Port>(Vec(minusX, firstExtraY + sectionSpacing + portSpacing),
                                            module, ReX::INPUT_LENGTH_MINUS));

        for (auto* knob : {startKnob_, lengthKnob_}) {
            knob->cvWraps = true;
            if (module != nullptr) {
                knob->cvSource = [module](int paramId, float value) {
                    return module->nudgedKnob(paramId, value);
                };
            }
        }

        auto* reset =
            createInputCentered<comp::Port>(Vec(center, mm2px(109.0F)), module, ReX::INPUT_RESET);
        reset->setTitle("reset");
        addInput(reset);
    }

    void step() override
    {
        ChainModuleWidget::step();
        applyStepCount(resolveStepCount());
    }

   private:
    [[nodiscard]] int resolveStepCount() const
    {
        return chain_ui::memberStepCount(
            dynamic_cast<const chain_ui::StepCountWidget*>(mainWidgetOf(module)));
    }

    void applyStepCount(int stepCount)
    {
        if (!stepCount_.take(stepCount)) { return; }
        for (auto* knob : {startKnob_, lengthKnob_}) {
            auto* quantity = dynamic_cast<ReXGateQuantity*>(knob->getParamQuantity());
            if (quantity == nullptr) { continue; }
            quantity->domain = stepCount;
            knob->onChange(ChangeEvent{});
        }
    }

    ReXGateKnobWidget* startKnob_ = nullptr;
    ReXGateKnobWidget* lengthKnob_ = nullptr;
    helper::Changed<int> stepCount_{chain_ui::kDefaultStepCount};
};

}  // namespace

Model* modelReX = createModel<ReX, ReXWidget>("ReX");
