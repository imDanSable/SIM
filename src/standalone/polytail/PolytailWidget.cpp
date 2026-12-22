#include "Polytail.hpp"

#include "../../comp/AnchoredLabel.hpp"
#include "../../comp/ColumnHeader.hpp"
#include "../../comp/Lcd.hpp"
#include "../../comp/LcdParam.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../theme/Palette.hpp"
#include "../../theme/ThemedModuleWidget.hpp"

#include <cmath>

namespace {

using sim_widget::kHp;

constexpr float kInX = kHp;
constexpr float kOutX = 3.0F * kHp;
constexpr float kLabelGap = 4.0F;
constexpr float kVoctY = sim_widget::kJackyStart;
constexpr float kGateY = kVoctY + sim_widget::kJackyNtxt;
constexpr float kCvY = kGateY + sim_widget::kJackyNtxt;

struct PolytailCutFlickerWidget : rack::widget::TransparentWidget {
    Polytail* module = nullptr;

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer != 1 || module == nullptr || !module->cut) { return; }
        constexpr double kPeriod = 1.2;
        constexpr float kMaxAlpha = 112.0F;
        const double wave = 0.5 - 0.5 * std::cos(2.0 * M_PI * rack::system::getTime() / kPeriod);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.0F, 0.0F, box.size.x, box.size.y, 3.0F);
        nvgFillColor(args.vg, palette::rgb(palette::overflowWarning,
                                           static_cast<std::uint8_t>(kMaxAlpha * wave)));
        nvgFill(args.vg);
    }
};

struct PolytailWidget : ThemedModuleWidget {
    explicit PolytailWidget(Polytail* module) : ThemedModuleWidget("Polytail")
    {
        setModule(module);
        auto* tails = createParam<comp::LcdParam>(Vec(), module, Polytail::PARAM_TAILS);
        tails->box = comp::lcdBox(Vec(kOutX, sim_widget::kDisplayY), tails->box.size);
        addParam(tails);
        auto* flicker = new PolytailCutFlickerWidget;
        flicker->box = tails->box;
        flicker->module = module;
        addChild(flicker);
        addChild(new comp::AnchoredLabel("tails", tails->box.pos.x - kLabelGap,
                                         sim_widget::kDisplayY,
                                         NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE));

        addRow("v/oct", kVoctY, module, Polytail::INPUT_VOCT, Polytail::OUTPUT_VOCT);
        addRow("gate", kGateY, module, Polytail::INPUT_GATE, Polytail::OUTPUT_GATE);
        addHeader("cv", kCvY);
        for (int lane = 0; lane < Polytail::kCvLanes; ++lane) {
            addJacks(kCvY + sim_widget::kJackySpace * static_cast<float>(lane), module,
                     Polytail::INPUT_CV + lane, Polytail::OUTPUT_CV + lane);
        }
    }

    void appendContextMenu(Menu* menu) override
    {
        ThemedModuleWidget::appendContextMenu(menu);
        auto* polytail = dynamic_cast<Polytail*>(this->module);
        if (polytail == nullptr) { return; }

        menu->addChild(new MenuSeparator);
        menu->addChild(createBoolPtrMenuItem("Track pitch & CV", "", &polytail->trackPitchCv));
        menu->addChild(createBoolPtrMenuItem(
            rack::string::f("Timing tolerance (%d samples)", Polytail::kTolerance), "",
            &polytail->timingTolerance));
        menu->addChild(createIndexSubmenuItem(
            "Channel order", {"By voice (AAABBB)", "Interleaved (ABABAB)"},
            [polytail] { return static_cast<size_t>(polytail->order); },
            [polytail](size_t index) { polytail->order = static_cast<Polytail::Order>(index); }));
    }

   private:
    void addRow(const char* title, float y, Polytail* module, int input, int output)
    {
        addHeader(title, y);
        addJacks(y, module, input, output);
    }

    void addHeader(const char* title, float rowY)
    { addChild(new comp::ColumnHeader(title, 2.0F, rowY - mm2px(comp::ColumnHeader::kRiseMm))); }

    void addJacks(float y, Polytail* module, int input, int output)
    {
        addInput(createInputCentered<comp::Port>(Vec(kInX, y), module, input));
        addOutput(createOutputCentered<comp::Port>(Vec(kOutX, y), module, output));
    }
};

}  // namespace

Model* modelPolytail = createModel<Polytail, PolytailWidget>("Polytail");
