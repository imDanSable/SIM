#include "Spike.hpp"

#include "SpikeResizePlan.hpp"

static_assert(spike_resize::kPageGates == Spike::kPageGates &&
              spike_resize::kMaxPages == Spike::kMaxPages);

#include "../../comp/ColumnHeader.hpp"
#include "../../comp/GateLatch.hpp"
#include "../../comp/Knob.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/Segment.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../helpers/ControlRate.hpp"
#include "../../helpers/DriverMenu.hpp"
#include "../../topology/ChainModuleWidget.hpp"
#include "../../topology/ChainResize.hpp"
#include "../../topology/StepCountWidget.hpp"
#include "SpikeQuattroSwitchWidget.hpp"

namespace {

static_assert(Spike::kPageGates == chain_ui::kDefaultStepCount &&
              Spike::kMaxGates == chain_ui::kMaxStepCount);

using ::sim_widget::kHp;
using ::sim_widget::kJackyNtxt;
using ::sim_widget::kJackySpace;
using ::sim_widget::kJackyStart;
using ::sim_widget::kLowRow;
using ::sim_widget::kModeSwitchY;

struct SpikeTintedTileWidget : SvgWidget {
    void draw(const DrawArgs& args) override
    {
        SvgWidget::draw(args);
        NVGcolor tint = palette::rgb(palette::pageTint.forTheme(currentTheme()));
        tint.a = palette::pageTintAlpha(currentTheme());
        nvgSave(args.vg);
        nvgBeginPath(args.vg);
        const float padding = mm2px(3.5F);
        const float inset = mm2px(1.0F);
        nvgRect(args.vg, inset, kJackyStart - padding, box.size.x - 2.0F * inset,
                (helper::kSegmentColumnSize - 1) * kJackySpace + 2.0F * padding);
        nvgFillColor(args.vg, tint);
        nvgFill(args.vg);
        nvgRestore(args.vg);
    }
};

struct SpikeWidget : ChainModuleWidget, chain_ui::StepCountWidget {
    explicit SpikeWidget(Spike* module) : ChainModuleWidget("Spike", module)
    {
        auto* mode = createParamCentered<comp::SpikeVerticalQuattroSwitchWidget>(
            Vec(2 * kHp, kModeSwitchY - 5.0F), module, Spike::PARAM_MODE);
        mode->setTitle("c", comp::LabelSide::Top);
        addParam(mode);

        float y = 42.814960637F;
        auto* driver = createInputCentered<comp::Port>(Vec(kHp, y), module, Spike::INPUT_DRIVER);
        driver->setTitle("drv.");
        addInput(driver);
        auto* reset = createInputCentered<comp::Port>(Vec(3 * kHp, y), module, Spike::INPUT_RST);
        reset->setTitle("reset");
        addInput(reset);
        y += kJackyNtxt / 2;
        addInput(createInputCentered<comp::Port>(Vec(2 * kHp, y), module, Spike::INPUT_NEXT));

        auto* duration =
            createParamCentered<comp::Knob>(Vec(kHp, kLowRow), module, Spike::PARAM_DURATION);
        duration->setTitle("dur.");
        addParam(duration);
        auto* gate = createOutputCentered<comp::Port>(Vec(3 * kHp, ::sim_widget::kOutputBadgeY),
                                                      module, Spike::OUTPUT_GATE);
        gate->setTitle("gate\nout", comp::Port::TitlePosition::Left);
        addOutput(gate);

        segment_ = new comp::Segment(module == nullptr);
        segment_->box.pos = Vec(0.0F, kJackyStart);
        segment_->box.size = Vec(spike_resize::kPageWidth, kJackyStart);
        addChild(segment_);

        for (int page = 0; page < Spike::kMaxPages; ++page) {
            Widget* parent = this;
            if (page > 0) {
                auto* group = new Widget;
                group->box.pos = Vec(spike_resize::kPageWidth * static_cast<float>(page), 0.0F);
                group->box.size = Vec(spike_resize::kPageWidth, box.size.y);
                addChild(group);
                pageGroups_[static_cast<std::size_t>(page - 1)] = group;
                parent = group;
            }
            addPage(parent, page, module);
        }

        composeTiles();
        layout(module != nullptr ? module->gateCount() : Spike::kPageGates);
    }

    void step() override
    {
        if (auto* spike = getModule<Spike>()) {
            const int count = spike->gateCount();
            if (!reconciled_ || count != layoutCount_) { reconcile(count); }
            const auto played = spike->displayGates();
            if (segment_ != nullptr) {
                segment_->setState({.marked = played,
                                    .maximum = static_cast<std::uint8_t>(count),
                                    .active = static_cast<std::uint8_t>(spike->displayActive())});
            }
            for (int gate = 0; gate < count; ++gate) {
                spike->lights[Spike::gateLightId(gate)].setBrightness(
                    spike->gateLight(gate, played));
            }
        }
        ChainModuleWidget::step();
    }

    void appendContextMenu(Menu* menu) override;

    [[nodiscard]] int addressableStepCount() const override
    {
        const auto* spike = dynamic_cast<const Spike*>(module);
        return spike != nullptr ? spike->gateCount() : chain_ui::kDefaultStepCount;
    }

    void applyGateCount(int count)
    {
        auto* spike = getModule<Spike>();
        if (spike == nullptr) { return; }
        spike->setGateCount(count);
        reconcile(spike->gateCount());
    }

   protected:
    void refreshPanel() override
    {
        ChainModuleWidget::refreshPanel();
        composeTiles();
        layout(layoutCount_);
    }

   private:
    static void addPage(Widget* parent, int page, Spike* module)
    {
        const auto pageIndex = static_cast<std::size_t>(page);
        for (int column = 0; column < 2; ++column) {
            parent->addChild(new comp::ColumnHeader(
                page * Spike::kPageGates + column * helper::kSegmentColumnSize + 1,
                static_cast<float>(1 + 2 * column)));
        }
        float y = kJackyStart;
        for (int j = 0; j < 8; ++j) {
            for (int column = 0; column < 2; ++column) {
                const int gate = page * Spike::kPageGates + column * 8 + j;
                parent->addChild(createLightParamCentered<comp::GateLatch>(
                    Vec(static_cast<float>(1 + 2 * column) * kHp, y), module,
                    Spike::gateParamId(gate), Spike::gateLightId(gate)));
            }
            y += kJackySpace;
        }

        auto* duration = createInputCentered<comp::Port>(Vec(kHp, kLowRow + kJackySpace), module,
                                                         Spike::kDurationCvInputs[pageIndex]);
        if (page > 0) { duration->setTitle("dur."); }
        parent->addChild(duration);
        auto* delay = createInputCentered<comp::Port>(Vec(3 * kHp, kLowRow + kJackySpace), module,
                                                      Spike::kDelayCvInputs[pageIndex]);
        delay->setTitle("dly.");
        parent->addChild(delay);
    }

    void composeTiles()
    {
        tiles_ = {};
        auto* panel = dynamic_cast<SvgPanel*>(getPanel());
        if (panel == nullptr) { return; }
        const auto svg = loadPluginSvg(panelAsset("SpikeTile"));
        for (std::size_t index = 0; index < tiles_.size(); ++index) {
            auto* tile = index % 2 == 0 ? new SpikeTintedTileWidget : new SvgWidget;
            tile->setSvg(svg);
            tile->box.pos = Vec(spike_resize::kPageWidth * static_cast<float>(index + 1), 0.0F);
            panel->fb->addChildBelow(tile, panel->panelBorder);
            tiles_[index] = tile;
        }
    }

    void layout(int count)
    {
        layoutCount_ = count;
        const int pages = spike_resize::pageCount(count);
        const float width = spike_resize::panelWidth(count);
        topology::chain_resize::setWidth(*this, width);
        if (segment_ != nullptr) { segment_->box.size.x = width; }
        for (std::size_t index = 0; index < pageGroups_.size(); ++index) {
            const bool shown = static_cast<int>(index) + 1 < pages;
            if (pageGroups_[index] != nullptr) { pageGroups_[index]->setVisible(shown); }
            if (tiles_[index] != nullptr) { tiles_[index]->setVisible(shown); }
        }
    }

    void reconcile(int count)
    {
        auto* rack = APP->scene != nullptr ? APP->scene->rack : nullptr;
        if (rack == nullptr || module == nullptr || rack->getModule(module->id) != this) { return; }
        const topology::chain_resize::Plan plan = topology::chain_resize::snapshotPlan(
            *rack, *this, spike_resize::panelWidth(count), ChainSide::Right);
        layout(count);
        for (const int inputId : Spike::hiddenCvInputs(spike_resize::pageCount(count))) {
            if (auto* port = getInput(inputId)) { rack->clearCablesOnPort(port); }
        }
        topology::chain_resize::place(*rack, *this, plan);
        reconciled_ = true;
    }

    comp::Segment* segment_ = nullptr;
    std::array<Widget*, Spike::kMaxPages - 1> pageGroups_{};
    std::array<SvgWidget*, Spike::kMaxPages - 1> tiles_{};
    int layoutCount_ = Spike::kPageGates;
    bool reconciled_ = false;
};

struct GateCountAction : history::ModuleAction {
    spike_resize::CountChange change;

    static void apply(std::int64_t moduleId, int count)
    {
        auto* widget = dynamic_cast<SpikeWidget*>(APP->scene->rack->getModule(moduleId));
        if (widget != nullptr) { widget->applyGateCount(count); }
    }

    void undo() override
    { apply(moduleId, change.applied(true)); }
    void redo() override
    { apply(moduleId, change.applied(false)); }
};

void SpikeWidget::appendContextMenu(Menu* menu)
{
    ChainModuleWidget::appendContextMenu(menu);
    auto* spike = dynamic_cast<Spike*>(module);
    if (spike == nullptr) { return; }
    menu->addChild(new MenuSeparator);
    appendControlRateMenu(menu);
    menu->addChild(createIndexSubmenuItem(
        "Gate count", {"16", "32", "48", "64"},
        [spike]() { return spike_resize::countItem(spike->gateCount()); },
        [spike, moduleId = spike->id](std::size_t index) {
            const auto change = spike_resize::pickCount(spike->gateCount(), index);
            if (!change) { return; }
            GateCountAction::apply(moduleId, change->applied(false));
            auto* action = new GateCountAction;
            action->name = "change Spike gate count";
            action->moduleId = moduleId;
            action->change = *change;
            APP->history->push(action);
        }));
    const auto topology = spike->uiTopology();
    const auto& left = topology.members[static_cast<std::size_t>(ChainSide::Left)];
    if (std::any_of(left.begin(), left.end(), [](const Connectable::UiMember& member) {
            return member.identity == NodeIdentity::ModX;
        })) {
        menu->addChild(createIndexSubmenuItem(
            "Modˣ chance", {"Per ratchet", "Whole step"},
            [spike]() { return static_cast<std::size_t>(spike->modxChanceMode()); },
            [spike](std::size_t mode) {
                if (mode <= static_cast<std::size_t>(Spike::ModxChanceMode::WholeStep)) {
                    spike->setModxChanceMode(static_cast<Spike::ModxChanceMode>(mode));
                }
            }));
    }
    appendDriverMenu(menu, spike, spike->phasorSelected());
}

}  // namespace

Model* modelSpike = createModel<Spike, SpikeWidget>("Spike");
