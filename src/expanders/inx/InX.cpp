#include "InX.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "../../topology/ControlNotice.hpp"

namespace {

struct InXModeQuantity : rack::engine::SwitchQuantity {
    std::string getDisplayValueString() override
    {
        if (static_cast<topology::InXMode>(std::lround(getValue())) == topology::InXMode::Combine) {
            const auto* mainWidget = mainWidgetOf(module);
            const auto* main = mainWidget != nullptr
                                   ? dynamic_cast<const Connectable*>(mainWidget->module)
                                   : nullptr;
            if (main != nullptr && (main->identity() == NodeIdentity::Spike ||
                                    main->identity() == NodeIdentity::Bank)) {
                return "AND";
            }
        }
        return SwitchQuantity::getDisplayValueString();
    }
};

}  // namespace

InX::InX() : Connectable(kNodeIdentity)
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configSwitch<InXModeQuantity>(PARAM_MODE, 0.0F, 2.0F, 0.0F, "Mode",
                                  {"Overwrite", "Insert", "Add"});
    for (int port = 0; port < INPUTS_LEN; ++port) {
        configInput(INPUTS + port, string::f("In %d", port + 1));
    }
}

void InX::onPortChange(const PortChangeEvent& event)
{
    if (event.type != Port::INPUT) { return; }
    if (event.portId < 0 || event.portId >= INPUTS_LEN) { return; }
    connected_[static_cast<std::size_t>(event.portId)] = event.connecting;
    connectionKnown_[static_cast<std::size_t>(event.portId)] = true;
    seenWidths_[static_cast<std::size_t>(event.portId)] = -1;
    widthCheckIn_ = kWidthCheckAfterPortChange;
}

void InX::checkWidths() noexcept
{
    bool changed = false;
    int patched = 0;
    for (int port = 0; port < INPUTS_LEN; ++port) {
        const int width = inputs[INPUTS + port].getChannels();
        changed |= width != seenWidths_[static_cast<std::size_t>(port)];
        patched |= width;
        seenWidths_[static_cast<std::size_t>(port)] = width;
    }
    if (patched != 0) { widthCheckIn_ = kWidthCheckPeriod; }
    if (changed) { noteMainStructure(); }
}

void InX::initializeConnectionState() noexcept
{
    if (connectionsInitialized_) { return; }
    for (int port = 0; port < INPUTS_LEN; ++port) {
        if (connectionKnown_[static_cast<std::size_t>(port)]) { continue; }
        connected_[static_cast<std::size_t>(port)] = inputs[INPUTS + port].isConnected();
        connectionKnown_[static_cast<std::size_t>(port)] = true;
    }
    connectionsInitialized_ = true;
}

topology::InXMode InX::mode()
{
    const int value = std::clamp(static_cast<int>(std::round(params[PARAM_MODE].getValue())), 0, 2);
    return static_cast<topology::InXMode>(value);
}

void InX::portChannels(std::array<int, topology::kMaxInXPorts>& widths)
{
    initializeConnectionState();
    widths = {};
    for (int port = 0; port < INPUTS_LEN; ++port) {
        if (!connected_[static_cast<std::size_t>(port)]) { continue; }
        widths[static_cast<std::size_t>(port)] = inputs[INPUTS + port].getChannels();
    }
}
