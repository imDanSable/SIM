#include "GrooverChannel.hpp"

#include "Tooltips.hpp"

GrooverChannel::GrooverChannel() : Satellite(kNodeIdentity)
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configOutput<HelpfulPortInfo>(OUTPUT_EOC, "Channel end of cycle")->description =
        "10 V for one beat each time the channel's whole pattern completes";
    configOutput<HelpfulPortInfo>(OUTPUT_EOB, "Channel end of bar")->description =
        "10 V for one beat each time a bar of the channel completes";
    configOutput<HelpfulPortInfo>(OUTPUT_STEP, "Channel current step")->description =
        "Voltage of the loop beat the channel plays, by the formula its menu picks";
    configOutput<HelpfulPortInfo>(OUTPUT_VELOCITY, "Channel velocity")->description =
        "Velocity CV of the channel\n0–10 V";
    configOutput<HelpfulPortInfo>(OUTPUT_DURATION, "Channel duration")->description =
        "Gate duration CV of the channel\n10 V for the longest slot the meter allows";
    configOutput<HelpfulPortInfo>(OUTPUT_GATE, "Channel")->description = "Gates of the channel";
}
