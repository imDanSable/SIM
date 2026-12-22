#include "GrooverChannel.hpp"
#include "GrooverPanel.hpp"
#include "HeldChannel.hpp"

#include "../../comp/CurrentStepMenu.hpp"
#include "../../comp/Lcd.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../helpers/Changed.hpp"
#include "../../theme/ThemedModuleWidget.hpp"
#include "../../topology/SatelliteMenu.hpp"

namespace {

using namespace groover;

constexpr float kCentreX = 2.0F * sim_widget::kHp;
constexpr float jackY(int output)
{ return sim_widget::kJackyStart + sim_widget::kJackyNtxt * static_cast<float>(output); }

HeldChannel channelOf(const GrooverChannel* module)
{ return {grooverOf(module), module != nullptr ? module->uiLink().seat : -1}; }

struct GrooverChannelSeatWidget : rack::widget::OpaqueWidget {
    GrooverChannel* module = nullptr;

    void draw(const DrawArgs& args) override
    { comp::drawLcdBackground(args.vg, box.size); }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer != 1) { return; }
        const auto channel = channelOf(module);
        comp::drawLcdText(args.vg, module != nullptr ? channel.shortLabel() : "KICK",
                          box.size.mult(0.5F), comp::kLcdTextSize,
                          module == nullptr || channel.plays() ? 0xffU : 0x66U);
    }

    void onButton(const ButtonEvent& e) override
    {
        const auto channel = channelOf(module);
        if (channel.seat < 0 || e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT ||
            (e.mods & RACK_MOD_MASK) != 0) {
            return;
        }
        appendSeatItems(rack::createMenu(), *module, [main = channel.main](int seat) {
            return HeldChannel{main, seat}.label("");
        });
        e.consume(this);
    }
};

struct GrooverChannelWidget : ThemedModuleWidget {
    explicit GrooverChannelWidget(GrooverChannel* module) : ThemedModuleWidget("GrooverChannel")
    {
        setModule(module);
        auto* seat = new GrooverChannelSeatWidget;
        seat->module = module;
        seat->box = comp::lcdBox(Vec(kCentreX, sim_widget::kDisplayY), kNameSize);
        addChild(seat);
        constexpr std::array<const char*, GrooverChannel::OUTPUTS_LEN> kTitles{
            "EOC", "EOB", "step", "velocity", "duration", "gate"};
        for (int output = 0; output < GrooverChannel::OUTPUTS_LEN; ++output) {
            auto* port =
                createOutputCentered<comp::Port>(Vec(kCentreX, jackY(output)), module, output);
            port->setTitle(kTitles[static_cast<std::size_t>(output)]);
            addOutput(port);
        }
        gate_ = new GrooverGateLightWidget(
            Vec(kCentreX - kGateLightGap, jackY(GrooverChannel::OUTPUT_GATE)));
        addChild(gate_);
    }

    void step() override
    {
        if (module != nullptr) {
            const auto channel = channelOf(getModule<GrooverChannel>());
            gate_->show(channel.gate(),
                        channel.plays() ? channel.main->displayGateAt(channel.seat) : -1);
            const std::string label = channel.label("Channel");
            if (label_.take(label)) {
                module->outputInfos[GrooverChannel::OUTPUT_EOC]->name = label + " end of cycle";
                module->outputInfos[GrooverChannel::OUTPUT_EOB]->name = label + " end of bar";
                module->outputInfos[GrooverChannel::OUTPUT_STEP]->name = label + " current step";
                module->outputInfos[GrooverChannel::OUTPUT_VELOCITY]->name = label + " velocity";
                module->outputInfos[GrooverChannel::OUTPUT_DURATION]->name = label + " duration";
                module->outputInfos[GrooverChannel::OUTPUT_GATE]->name = label;
            }
        }
        ThemedModuleWidget::step();
    }

    void appendContextMenu(Menu* menu) override
    {
        ThemedModuleWidget::appendContextMenu(menu);
        auto* grooverChannel = getModule<GrooverChannel>();
        appendSatelliteMenu(menu, grooverChannel);
        if (grooverChannel != nullptr) { comp::appendCurrentStepMenu(menu, grooverChannel); }
    }

   private:
    GrooverGateLightWidget* gate_ = nullptr;
    helper::Changed<std::string> label_{"Channel"};
};

}  // namespace

Model* modelGrooverChannel = createModel<GrooverChannel, GrooverChannelWidget>("GrooverChannel");
