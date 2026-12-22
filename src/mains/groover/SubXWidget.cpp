#include "SubX.hpp"

#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../topology/ChainModuleWidget.hpp"

namespace {

struct SubXWidget : ChainModuleWidget {
    explicit SubXWidget(SubX* module) : ChainModuleWidget("SubX", module)
    {
        using sim_widget::kHp;
        constexpr std::array<const char*, SubX::INPUTS_LEN> kTitles{
            "beats", "bars", "rate", "tuplet\ncount", "ratchet\ncount"};
        for (int input = 0; input < SubX::INPUTS_LEN; ++input) {
            const float y =
                sim_widget::kJackyStart + sim_widget::kParamJackNtxt * static_cast<float>(input);
            auto* port = createInputCentered<comp::Port>(Vec(2.0F * kHp, y), module, input);
            port->setTitle(kTitles[static_cast<std::size_t>(input)]);
            addInput(port);
        }
    }
};

}  // namespace

Model* modelSubX = createModel<SubX, SubXWidget>("SubX");
