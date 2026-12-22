#include "Coerce.hpp"

#include <type_traits>

#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../theme/ThemedModuleWidget.hpp"

namespace {

template <typename BASE, int PORTS>
struct CoerceWidget : ThemedModuleWidget {
    explicit CoerceWidget(BASE* module)
        : ThemedModuleWidget(std::is_same_v<BASE, Coerce1> ? "Coerce" : "Coerce6")
    {
        setModule(module);
        if constexpr (PORTS == 1) {
            const float x = mm2px(5.08F);
            const auto rowY = [](int row) { return ::sim_widget::kIoFirstY + 45.0F * row; };
            auto* input = createInputCentered<comp::Port>(Vec(x, rowY(0)), module, BASE::IN1_INPUT);
            input->setTitle("in");
            addInput(input);
            auto* trigger =
                createInputCentered<comp::Port>(Vec(x, rowY(1)), module, BASE::TRIGGER_INPUT);
            trigger->setTitle("trig");
            addInput(trigger);
            auto* quantize =
                createInputCentered<comp::Port>(Vec(x, rowY(2)), module, BASE::SELECTIONS1_INPUT);
            quantize->setTitle("quant.");
            addInput(quantize);
            auto* output =
                createOutputCentered<comp::Port>(Vec(x, rowY(3)), module, BASE::OUT1_OUTPUT);
            output->setTitle("out");
            addOutput(output);
        }
        else {
            float y = 30.0F;
            for (int i = 0; i < PORTS; i++) {
                addInput(createInputCentered<comp::Port>(mm2px(Vec(5.08F, y)), module,
                                                         BASE::IN1_INPUT + i));
                addInput(createInputCentered<comp::Port>(mm2px(Vec(15.24F, y)), module,
                                                         BASE::SELECTIONS1_INPUT + i));
                addOutput(createOutputCentered<comp::Port>(mm2px(Vec(25.48F, y)), module,
                                                           BASE::OUT1_OUTPUT + i));
                y += 10.0F;
            }
            auto* trigger =
                createInputCentered<comp::Port>(mm2px(Vec(15.24F, y)), module, BASE::TRIGGER_INPUT);
            trigger->setTitle("trig");
            addInput(trigger);
        }
    }

    void appendContextMenu(Menu* menu) override
    {
        ThemedModuleWidget::appendContextMenu(menu);
        auto* coerce = dynamic_cast<Coerce*>(this->module);
        if (coerce == nullptr) { return; }

        menu->addChild(new MenuSeparator);
        menu->addChild(createCheckMenuItem(
            "Octave Fold", "",
            [coerce]() { return coerce->restrictMethod == Coerce::RestrictMethod::OctaveFold; },
            [coerce]() { coerce->restrictMethod = Coerce::RestrictMethod::OctaveFold; }));
        menu->addChild(createCheckMenuItem(
            "Restrict", "",
            [coerce]() { return coerce->restrictMethod == Coerce::RestrictMethod::RESTRICT; },
            [coerce]() { coerce->restrictMethod = Coerce::RestrictMethod::RESTRICT; }));
        menu->addChild(new MenuSeparator);
        menu->addChild(createCheckMenuItem(
            "Up", "",
            [coerce]() { return coerce->roundingMethod == helpers::quantize::Direction::Up; },
            [coerce]() { coerce->roundingMethod = helpers::quantize::Direction::Up; }));
        menu->addChild(createCheckMenuItem(
            "Closest", "",
            [coerce]() { return coerce->roundingMethod == helpers::quantize::Direction::Closest; },
            [coerce]() { coerce->roundingMethod = helpers::quantize::Direction::Closest; }));
        menu->addChild(createCheckMenuItem(
            "Down", "",
            [coerce]() { return coerce->roundingMethod == helpers::quantize::Direction::Down; },
            [coerce]() { coerce->roundingMethod = helpers::quantize::Direction::Down; }));
        menu->addChild(new MenuSeparator);
    }
};

}  // namespace

Model* modelCoerce6 = createModel<Coerce6, CoerceWidget<Coerce6, 6>>("Coerce6");
Model* modelCoerce = createModel<Coerce1, CoerceWidget<Coerce1, 1>>("Coerce");
