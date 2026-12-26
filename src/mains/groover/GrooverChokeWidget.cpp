#include "GrooverChoke.hpp"
#include "GrooverChokeLists.hpp"
#include "GrooverPanel.hpp"
#include "GrooverPreview.hpp"

#include <optional>

#include "../../comp/ColumnHeader.hpp"
#include "../../comp/Knob.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../topology/ChainModuleWidget.hpp"

namespace {

using namespace groover;

constexpr float kChokersHp = 2.0F;
constexpr float kChokedHp = 8.0F;
constexpr float kListWidth = comp::kLcdWideWidth;
constexpr float kChokedX = (kChokedHp - kChokersHp) * sim_widget::kHp;
constexpr float kPickedLineMm = 0.506F;

struct GrooverChokeListsWidget : HoverTipped<rack::widget::OpaqueWidget> {
    explicit GrooverChokeListsWidget(GrooverChoke* module) : module_(module)
    {
        box.pos = Vec(kChokersHp * sim_widget::kHp - kListWidth * 0.5F, kPickerRowsTop);
        box.size = Vec(kChokedX + kListWidth, rowEnd(GrooverChoke::kChannels - 1));
    }

    void draw(const DrawArgs& args) override
    {
        drawRowsBackground(args.vg, Vec(kListWidth, box.size.y));
        nvgSave(args.vg);
        nvgTranslate(args.vg, kChokedX, 0.0F);
        drawRowsBackground(args.vg, Vec(kListWidth, box.size.y));
        nvgRestore(args.vg);
    }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer != 1) { return; }
        NVGcontext* vg = args.vg;
        const Groover* groover = grooverOf(module_);
        int pick = 0;
        int voices = Preview::kVoices;
        Channels chokedByPick;
        if (module_ != nullptr) {
            pick = lists(groover).picked();
            voices = groover != nullptr ? groover->displayVoices() : 0;
            for (int choker = 0; choker < GrooverChoke::kChannels; ++choker) {
                if (choker != pick) {
                    drawLines(vg, choker, module_->targets(choker), voices, false);
                }
            }
            if (pick >= 0) { chokedByPick = module_->targets(pick); }
            drawLines(vg, pick, chokedByPick, voices, true);
        }

        for (int channel = 0; channel < GrooverChoke::kChannels; ++channel) {
            using enum RowInk;
            const float y = rowMiddle(channel);
            const std::string name = PanelChannel{groover, channel}.shortLabel();
            const RowInk ink = channel < voices ? Playing : Dim;
            const bool refused = groover != nullptr && groover->layerBlinking(channel);
            drawRow(vg, kListWidth, y, name, refused ? Refused : channel == pick ? Picked : ink);
            nvgSave(vg);
            nvgTranslate(vg, kChokedX, 0.0F);
            drawRow(vg, kListWidth, y, name,
                    chokedByPick.has(channel) ? Picked
                    : channel == pick         ? Dim
                                              : ink);
            nvgRestore(vg);
        }
    }

    void onButton(const ButtonEvent& e) override
    {
        auto* groover = grooverOf(module_);
        const auto row = GrooverChokeLists::rowAt(e.pos, kListWidth, kChokedX);
        if (groover == nullptr || !row || e.action != GLFW_PRESS ||
            e.button != GLFW_MOUSE_BUTTON_LEFT) {
            return;
        }
        if (row->choked) { lists(groover).toggle(row->channel); }
        else {
            groover->pickLayer(row->channel);
        }
        e.consume(this);
    }

    void onHover(const HoverEvent& e) override
    {
        OpaqueWidget::onHover(e);
        hovered_ = GrooverChokeLists::rowAt(e.pos, kListWidth, kChokedX);
    }

    void onEnter(const EnterEvent& e) override
    {
        tip_.show([this] {
            if (module_ == nullptr || !hovered_) { return std::string(); }
            const auto shown = lists(grooverOf(module_));
            return hovered_->choked ? shown.chokedTip(hovered_->channel)
                                    : shown.chokerTip(hovered_->channel);
        });
        OpaqueWidget::onEnter(e);
    }

   private:
    using Channels = helper::VoiceMask;

    GrooverChoke* module_;
    std::optional<GrooverChokeLists::Row> hovered_;

    [[nodiscard]] GrooverChokeLists lists(const Groover* groover) const
    { return {module_, groover}; }

    static void drawLines(NVGcontext* vg, int choker, Channels targets, int voices, bool picked)
    {
        const Channels lit = choker < voices ? targets & Channels::first(voices) : Channels{};
        for (const bool dim : {true, false}) {
            const Channels ends = dim ? targets.without(lit) : lit;
            if (ends.none()) { continue; }
            nvgBeginPath(vg);
            for (const int target : ends) {
                nvgMoveTo(vg, kListWidth, rowMiddle(choker));
                nvgLineTo(vg, kChokedX, rowMiddle(target));
            }
            nvgStrokeWidth(vg, picked ? rack::mm2px(kPickedLineMm) : 1.0F);
            nvgStrokeColor(vg,
                           picked ? themed(kLitAccent, dim ? 0.5F : 1.0F)
                           : dim  ? palette::rgb(palette::panelText.forTheme(currentTheme()), 0x33U)
                                  : rack::componentlibrary::SCHEME_BLUE);
            nvgStroke(vg);
        }
    }
};

struct GrooverChokeWidget : ChainModuleWidget {
    explicit GrooverChokeWidget(GrooverChoke* module) : ChainModuleWidget("GrooverChoke", module)
    {
        auto* lists = new GrooverChokeListsWidget(module);
        addChild(lists);
        addChild(new comp::ColumnHeader("chokes", kChokersHp, *lists));
        addChild(new comp::ColumnHeader("choked", kChokedHp, *lists));
        auto* slew = createParamCentered<comp::SingleKnob>(
            Vec(5.0F * sim_widget::kHp, sim_widget::kOutputBadgeY), module,
            GrooverChoke::PARAM_SLEW);
        slew->setTitle("slew");
        addParam(slew);
    }
};

}  // namespace

Model* modelGrooverChoke = createModel<GrooverChoke, GrooverChokeWidget>("GrooverChoke");
