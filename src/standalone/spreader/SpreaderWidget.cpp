#include "Spreader.hpp"

#include "../../comp/Knob.hpp"
#include "../../comp/Lcd.hpp"
#include "../../comp/LcdParam.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../helpers/ControlRate.hpp"
#include "../../theme/ThemedModuleWidget.hpp"

namespace {

using sim_widget::kHp;
constexpr float kRow = sim_widget::kJackyNtxt;
constexpr float kCvGap = sim_widget::kJackySpace;

struct SpreaderWidget : ThemedModuleWidget {
    explicit SpreaderWidget(Spreader* module) : ThemedModuleWidget("Spreader")
    {
        setModule(module);
        float y = sim_widget::kJackyStart;
        auto* in = createInputCentered<comp::Port>(Vec(kHp, y), module, Spreader::INPUT_IN);
        in->setTitle("in");
        addInput(in);
        auto* trigger =
            createInputCentered<comp::Port>(Vec(kHp, y += kRow), module, Spreader::INPUT_TRIGGER);
        trigger->setTitle("trig");
        addInput(trigger);
        addBound("min", y += kRow, module, Spreader::PARAM_MIN, Spreader::INPUT_MIN);
        addBound("max", y += kRow + kCvGap, module, Spreader::PARAM_MAX, Spreader::INPUT_MAX);
        auto* out = createOutputCentered<comp::Port>(Vec(kHp, y += kCvGap + kRow), module,
                                                     Spreader::OUTPUT_OUT);
        out->setTitle("out");
        addOutput(out);

        auto* channels = createParam<comp::LcdParam>(Vec(), module, Spreader::PARAM_CHANNELS);
        channels->box = comp::lcdBox(Vec(kHp, y + kRow), channels->box.size);
        channels->title = "chn.";
        addParam(channels);
    }

    void appendContextMenu(Menu* menu) override
    {
        ThemedModuleWidget::appendContextMenu(menu);
        menu->addChild(new MenuSeparator);
        appendControlRateMenu(menu);
    }

   private:
    void addBound(const char* title, float y, Spreader* module, int param, int cv)
    {
        auto* knob = createParamCentered<comp::Knob>(Vec(kHp, y), module, param);
        knob->setTitle(title);
        addParam(knob);
        addInput(createInputCentered<comp::Port>(Vec(kHp, y + kCvGap), module, cv));
    }
};

}  // namespace

Model* modelSpreader = createModel<Spreader, SpreaderWidget>("Spreader");
