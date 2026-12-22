#include "ViaObservation.hpp"

ViaObservation::ViaObservation(Connectable& main, int sourceInput, int mainOutput) noexcept
    : SequenceObservation(main, mainOutput), sourceInput_(sourceInput)
{
}

void ViaObservation::onPortChange(const Module::PortChangeEvent& event) noexcept
{
    if (event.type == Port::INPUT && event.portId == sourceInput_) {
        inputConnected_ = event.connecting;
        baseWidth_ = -1;
    }
    else if (event.type == Port::OUTPUT) {
        SequenceObservation::onPortChange(event);
    }
    else {
        return;
    }
}
