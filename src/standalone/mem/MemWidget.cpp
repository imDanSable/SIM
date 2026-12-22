#include "Mem.hpp"

#include "../../comp/Port.hpp"
#include "../../theme/ThemedModuleWidget.hpp"

namespace {

struct MemWidget : ThemedModuleWidget {
    explicit MemWidget(Mem* module) : ThemedModuleWidget("Mem")
    {
        setModule(module);
        float y = 73.82F;
        auto* data = createInputCentered<comp::Port>(Vec(15.0F, y), module, Mem::DATA_INPUT);
        data->setTitle("in");
        addInput(data);
        auto* reset =
            createInputCentered<comp::Port>(Vec(15.0F, y += 35.43F), module, Mem::RESET_INPUT);
        reset->setTitle("reset");
        addInput(reset);
        auto* writeAddr =
            createInputCentered<comp::Port>(Vec(15.0F, y += 35.43F), module, Mem::WRITE_ADDR_INPUT);
        writeAddr->setTitle("addr.");
        writeAddr->setTitleOffset(-3.0F);
        addInput(writeAddr);
        auto* writeTrigger =
            createInputCentered<comp::Port>(Vec(15.0F, y += 35.43F), module, Mem::WRITE_TRIG_INPUT);
        writeTrigger->setTitle("write");
        addInput(writeTrigger);
        y += 47.24F;
        auto* readAddr =
            createInputCentered<comp::Port>(Vec(15.0F, y), module, Mem::READ_ADDR_INPUT);
        readAddr->setTitle("addr.");
        readAddr->setTitleOffset(-3.0F);
        addInput(readAddr);
        auto* readTrigger =
            createInputCentered<comp::Port>(Vec(15.0F, y += 35.43F), module, Mem::READ_TRIG_INPUT);
        readTrigger->setTitle("read");
        addInput(readTrigger);
        auto* output =
            createOutputCentered<comp::Port>(Vec(15.0F, y += 35.43F), module, Mem::OUT_OUTPUT);
        output->setTitle("out");
        addOutput(output);
    }
};

}  // namespace

Model* modelMem = createModel<Mem, MemWidget>("Mem");
