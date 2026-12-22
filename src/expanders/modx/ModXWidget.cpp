#include "ModX.hpp"

#include "../../comp/Knob.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../topology/ChainModuleWidget.hpp"

using ::sim_widget::kHp;
using ::sim_widget::kJackyNtxt;
using ::sim_widget::kJackySpace;
using ::sim_widget::kJackyStart;

namespace {

struct ModXWidget : ChainModuleWidget {
    explicit ModXWidget(ModX* module) : ChainModuleWidget("ModX", module)
    {
        constexpr float kSectionGap = 5.0F;
        float y = kJackyStart;
        auto* probability =
            createParamCentered<comp::SingleKnob>(Vec(kHp, y), module, ModX::PARAM_PROB);
        probability->setTitle("rnd.");
        addParam(probability);
        addInput(
            createInputCentered<comp::Port>(Vec(kHp, y += kJackySpace), module, ModX::INPUT_PROB));

        y += kSectionGap;
        auto* repetitions =
            createInputCentered<comp::Port>(Vec(kHp, y += kJackyNtxt), module, ModX::INPUT_REPS);
        repetitions->setTitle("reps.");
        addInput(repetitions);
        auto* repetitionDuration = createParamCentered<comp::SingleKnob>(
            Vec(kHp, y += kJackyNtxt), module, ModX::PARAM_REP_DUR);
        repetitionDuration->setTitle("dur.");
        addParam(repetitionDuration);

        auto* glideDuration = createParamCentered<comp::SingleKnob>(Vec(kHp, y += kJackyNtxt + 8),
                                                                    module, ModX::PARAM_GLIDE_TIME);
        glideDuration->setTitle("glide");
        addParam(glideDuration);
        auto* glide =
            createInputCentered<comp::Port>(Vec(kHp, y += kJackyNtxt), module, ModX::INPUT_GLIDE);
        glide->setTitle("dur.");
        addInput(glide);
        auto* glideShape = createParamCentered<comp::SingleKnob>(Vec(kHp, y += kJackyNtxt), module,
                                                                 ModX::PARAM_GLIDE_SHAPE);
        glideShape->setTitle("shape");
        addParam(glideShape);
    }
};

}  // namespace

Model* modelModX = createModel<ModX, ModXWidget>("ModX");
