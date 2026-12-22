#include "Via.hpp"

Via::Via() : Main(kNodeIdentity), observation_(*this, INPUT, OUTPUT)
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configInput(INPUT, "CV");
    configInput(INPUT_CLK, "Trigger");
    configOutput(OUTPUT, "CV");
    observation_.bindChain();
}

void Via::onPortChange(const PortChangeEvent& event)
{
    if (event.type == Port::INPUT && event.portId == INPUT_CLK) {
        mode_ = event.connecting ? HoldMode::Sample : HoldMode::Track;
    }
    observation_.onPortChange(event);
    noteStructureChange();
}

[[gnu::always_inline]] inline void Via::route(const ProcessArgs&, Notices notices)
{
    bool readControls = notices.structural();
    if (readControls) [[unlikely]] { observation_.adoptStructure(); }
    observation_.readReXTriggers();
    if (mode_ == HoldMode::Sample) {
        const bool clocked = observation_.clockTriggered(INPUT_CLK);
        if (observation_.baseWidthMoved()) { noteStructureChange(); }
        if (!(clocked || readControls)) { return; }
        readControls = true;
    }
    else if (controlsDue()) {
        readControls = true;
    }
    if (observation_.demanded()) { publishSequence(readControls); }
}

template class Main<Via>;
