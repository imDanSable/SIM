#include "Bank.hpp"

#include "../../helpers/VoltageSpan.hpp"

Bank::Bank()
    : Main(kNodeIdentity),
      observation_(*this,
                   PARAM_GATE,
                   PARAM_VOLTAGE_MAGNITUDE,
                   PARAM_BIPOLAR,
                   LIGHT_GATE,
                   OUTPUT_MAIN)
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    for (int gate = 0; gate < kGates; ++gate) {
        configSwitch(PARAM_GATE + gate, 0.0F, 1.0F, 0.0F, string::f("Gate %d", gate + 1),
                     {"Off", "On"});
    }
    auto* magnitude = configSwitch(PARAM_VOLTAGE_MAGNITUDE, 0.0F, 4.0F, 4.0F, "Voltage range",
                                   {"1 V", "2 V", "3 V", "5 V", "10 V"});
    auto* bipolar = configSwitch(PARAM_BIPOLAR, 0.0F, 1.0F, 0.0F, "Bipolar", {"Off", "On"});
    for (auto* quantity : {magnitude, bipolar}) {
        quantity->resetEnabled = false;
        quantity->randomizeEnabled = false;
    }
    configOutput(OUTPUT_MAIN, "Main");
}

void Bank::onPortChange(const PortChangeEvent& event)
{
    observation_.onPortChange(event);
    noteStructureChange();
}

void Bank::dataFromJson(json_t* rootJ)
{
    const json_t* range = json_object_get(rootJ, "voltageRange");
    voltage::Magnitude magnitude = voltage::Magnitude::Ten;
    bool bipolar = false;
    if (json_is_integer(range) &&
        voltage::migrateLegacyRange(static_cast<int>(json_integer_value(range)), magnitude,
                                    bipolar)) {
        params[PARAM_VOLTAGE_MAGNITUDE].setValue(static_cast<float>(magnitude));
        params[PARAM_BIPOLAR].setValue(bipolar ? 1.0F : 0.0F);
    }
}
