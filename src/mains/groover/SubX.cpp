#include "SubX.hpp"

#include <utility>

#include "Tooltips.hpp"

SubX::SubX() : Connectable(kNodeIdentity)
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    for (const auto& [id, name] : {std::pair{INPUT_BEATS_CV, "Beats per bar CV"},
                                   {INPUT_BARS_CV, "Bars per pattern CV"},
                                   {INPUT_RATE_CV, "Rate CV"},
                                   {INPUT_TUPLET_COUNT_CV, "Tuplet count CV"},
                                   {INPUT_RATCHET_COUNT_CV, "Ratchet count CV"}}) {
        configInput<HelpfulPortInfo>(id, name)->description =
            "Adds to the LCD: 10 V moves it across its whole range, to whole numbers";
    }
}
