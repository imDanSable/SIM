#include "Tie.hpp"

#include "../../comp/Knob.hpp"
#include "../../comp/Port.hpp"
#include "../../theme/ThemedModuleWidget.hpp"

namespace {

struct TieWidget : ThemedModuleWidget {
    explicit TieWidget(Tie* module) : ThemedModuleWidget("Tie")
    {
        setModule(module);
        float y = 74.0F;
        auto* inputVoct = createInputCentered<comp::Port>(Vec(15.0F, y), module, Tie::INPUT_VOCT);
        inputVoct->setTitle("v/oct");
        addInput(inputVoct);
        auto* inputGate =
            createInputCentered<comp::Port>(Vec(15.0F, y += 34.0F), module, Tie::INPUT_GATE);
        inputGate->setTitle("gate");
        addInput(inputGate);
        auto* glide =
            createParamCentered<comp::Knob>(Vec(15.0F, y += 34.0F), module, Tie::PARAM_GLIDE_TIME);
        glide->setTitle("dur.");
        addParam(glide);
        addInput(createInputCentered<comp::Port>(Vec(15.0F, y += 22.0F), module,
                                                 Tie::INPUT_GLIDE_TIME_CV));
        auto* shape =
            createParamCentered<comp::SingleKnob>(Vec(15.0F, y += 34.0F), module, Tie::PARAM_SHAPE);
        shape->setTitle("shape");
        addParam(shape);
        auto* outputActive =
            createOutputCentered<comp::Port>(Vec(15.0F, y += 34.0F), module, Tie::OUTPUT_ACTIVE);
        outputActive->setTitle("active");
        addOutput(outputActive);
        auto* outputVoct =
            createOutputCentered<comp::Port>(Vec(15.0F, y += 34.0F), module, Tie::OUTPUT_VOCT);
        outputVoct->setTitle("v/oct");
        addOutput(outputVoct);
        auto* outputGate =
            createOutputCentered<comp::Port>(Vec(15.0F, y += 34.0F), module, Tie::OUTPUT_GATE);
        outputGate->setTitle("gate");
        addOutput(outputGate);
        addParam(createParamCentered<comp::SingleKnob>(Vec(15.0F, y += 22.0F), module,
                                                       Tie::PARAM_SAMPLE_DELAY));
    }
};

}  // namespace

Model* modelTie = createModel<Tie, TieWidget>("Tie");
