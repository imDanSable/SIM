#include "../../plugin.hpp"
#include "../../theme/ThemedModuleWidget.hpp"

namespace {

struct Blank : Module {
    Blank()
    { config(0, 0, 0, 0); }

    void process(const ProcessArgs& args) override
    { (void)args; }
};

struct BlankWidget : ThemedModuleWidget {
    explicit BlankWidget(Blank* module) : ThemedModuleWidget("Blank")
    { setModule(module); }
};

}  // namespace

Model* modelBlank = createModel<Blank, BlankWidget>("Blank");
