#include "Groover.hpp"
#include "GrooverDisplay.hpp"
#include "GrooverFrame.hpp"
#include "GrooverGroupingWidget.hpp"
#include "GrooverLayerCommands.hpp"
#include "GrooverPanel.hpp"
#include "GrooverPanelWidths.hpp"
#include "GrooverPatternWidget.hpp"
#include "GrooverPreview.hpp"
#include "GrooverScoreWidget.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "../../comp/AnchoredLabel.hpp"
#include "../../comp/Knob.hpp"
#include "../../comp/LcdParam.hpp"
#include "../../comp/ModeSwitch.hpp"
#include "../../comp/Port.hpp"
#include "../../comp/TriColorSwitch.hpp"
#include "../../comp/VerticalSwitch.hpp"
#include "../../comp/WidgetConstants.hpp"
#include "../../topology/ChainModuleWidget.hpp"
#include "../../topology/ChainResize.hpp"
#include "Tooltips.hpp"

using comp::kLcdHeight;
using groover::drawGroupHeader;
using groover::kColumnPitch;
using groover::kNameSize;
using groover::kPortRadius;
using groover::kStructureY;
using groover::strokeHairline;
using groover_panel::contentX;
using groover_panel::kFlapWidth;
using groover_panel::kMainWidth;
using groover_panel::kPickerWidth;
using groover_panel::panelWidth;

namespace {

constexpr float kMargin = 11.0F;
constexpr float kLeft = 36.5F + sim_widget::kHp;
constexpr float kJackGap = sim_widget::kJackySpace;
constexpr int kNoCv = -1;
constexpr float kKnobRadius = 11.25F;
constexpr float kSmallKnobRadius = 7.745F;
constexpr float kHeaderHeight = comp::kSwitchLabelSizeMm * 75.0F / 25.4F;
constexpr float kTitleGap = 7.5F;
constexpr float kHeaderGap = kTitleGap + kHeaderHeight + 1.0F + kKnobRadius;
constexpr float kSectionGap = 12.0F;
constexpr float kSmallPitch = 28.0F;
constexpr float kGroupSpace = 8.0F;
constexpr float kHeaderSpace = kSmallPitch + kGroupSpace - kMargin - kPortRadius;
constexpr float kGroupPitch = kHeaderGap + kJackGap + kPortRadius + kSectionGap + kHeaderHeight;
constexpr float kTupletY = kStructureY + kGroupPitch;
constexpr float kExpressionY = kTupletY + kGroupPitch;
constexpr float kRotationY = kExpressionY + kGroupPitch;

constexpr float kCellWidth = comp::kLcdCellWidth;
const Vec kCellSize{kCellWidth, kLcdHeight};
constexpr float controlX(int column)
{ return kLeft + kMargin + kColumnPitch * static_cast<float>(column); }

constexpr float sideX(int column)
{ return controlX(4 + column) + kColumnPitch * 0.5F; }

constexpr float kFlapMargin = 9.0F;
constexpr float kHandleWidth = 13.0F;
constexpr float kHandleHeight = 16.0F;
constexpr float kHandleTop = 9.0F;
constexpr float kPatternSize = kFlapWidth - 3.0F * kFlapMargin;
constexpr float kPatternTop = kFlapMargin + 10.0F;
constexpr float kCircleTop = 28.0F;
constexpr float kCircleSize = 263.0F;
constexpr float kScoreHeight = 56.0F;

constexpr float kPickerX = sim_widget::kHp - kLcdHeight * 0.5F;
constexpr float kNameTop = 31.0F;
const float kNumbersTop = kNameTop + kNameSize.x + 6.0F;
const float kNumberPadding = rack::mm2px(0.8F);
constexpr float kNumberHeight = 10.0F;
constexpr float kPickerPitch = 12.0F;
constexpr float kPickerGroupGap = 4.0F;
constexpr float kPickerY = 14.5F;
constexpr float kTitleRight = kPickerWidth + kMainWidth * 0.5F + 44.35F;

constexpr float kHintSize = kHeaderHeight * 1.1F;

constexpr palette::ThemedColor kLitAccent{palette::panelAccent.vapor, palette::panelAccent.dark,
                                          palette::panelAccent.dark};

template <typename Base>
struct GrooverLayerControlWidget : Base {
    void appendContextMenu(Menu* menu) override
    {
        Base::appendContextMenu(menu);
        menuOverlay_ = menu->getAncestorOfType<rack::ui::MenuOverlay>();
        menuParamId_ = this->paramId;
    }

    void step() override
    {
        if (menuOverlay_ && this->paramId != menuParamId_) { menuOverlay_->requestDelete(); }
        Base::step();
    }

   private:
    rack::WeakPtr<rack::ui::MenuOverlay> menuOverlay_;
    int menuParamId_ = -1;
};

struct GrooverCellLabel : comp::AnchoredLabel {
    using AnchoredLabel::AnchoredLabel;

    void draw(const DrawArgs& args) override
    { AnchoredLabel::drawLayer(args, 1); }

    void drawLayer(const DrawArgs&, int) override {}
};

struct GrooverCountCellWidget : GrooverLayerControlWidget<comp::LcdParam> {
    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (module != nullptr) { GrooverLayerControlWidget::drawLayer(args, layer); }
        else if (layer == 1) {
            comp::drawLcdText(args.vg,
                              std::to_string(static_cast<int>(groover::Preview::control(paramId))),
                              box.size.mult(0.5F));
        }
    }
};

void appendPolyphony(Menu* menu, Groover* groover)
{
    std::vector<std::string> labels{"Follow clock"};
    for (int voices = 1; voices <= Groover::kMaxVoices; ++voices) {
        labels.push_back(std::to_string(voices));
    }
    menu->addChild(createIndexSubmenuItem(
        "Polyphony", labels, [groover] { return static_cast<std::size_t>(groover->polyphony); },
        [groover](std::size_t polyphony) {
            groover->polyphony = static_cast<int>(polyphony);
            groover->noteStructureChange();
        }));
}

void appendRandomRank(Menu* menu, Groover* groover)
{
    menu->addChild(createIndexSubmenuItem(
        "Operator",
        {"Uniform", "Gaussian", "Window", "Partial shuffle", "Neighbor swaps", "Stratum shuffle"},
        [groover]() { return static_cast<std::size_t>(groover->rankOperator); },
        [groover](std::size_t index) {
            groover->rankOperator = static_cast<groover::RankOperator>(index);
        }));
    menu->addChild(createIndexSubmenuItem(
        "Re-roll", {"Each loop, Reset replays", "Each loop, fresh", "Frozen"},
        [groover]() { return static_cast<std::size_t>(groover->rankReroll); },
        [groover](std::size_t index) {
            groover->rankReroll = static_cast<Groover::RankReroll>(index);
        }));
}

struct GrooverRandomRankKnob : comp::SingleKnob {
    void appendContextMenu(Menu* menu) override
    {
        if (auto* groover = dynamic_cast<Groover*>(module)) {
            menu->addChild(new MenuSeparator);
            appendRandomRank(menu, groover);
        }
    }
};

struct GrooverChannelNameFieldWidget : rack::app::LedDisplayTextField {
    static inline const Rect kRest{kPickerX, kNameTop, kLcdHeight, kNameSize.x};
    static inline const Rect kEditing{kRest.getRight() + 4.0F, kNameTop, kNameSize.x, kNameSize.y};

    static constexpr float kOneLine = std::numeric_limits<float>::infinity();

    Groover* module = nullptr;

    GrooverChannelNameFieldWidget()
    {
        fontPath = rack::asset::plugin(pluginInstance, comp::kLcdFont);
        color = palette::rgb(palette::Color::white);
        textOffset = Vec(2.0F, kNameSize.y * 0.5F + comp::kLcdTextSize * 0.35F - 14.0F);
        multiline = false;
        box = kRest;
    }

    bool editing() const
    { return APP->event->selectedWidget == this; }

    void step() override
    {
        const int shown = module != nullptr ? module->shownLayer() : 0;
        if (editing() && shown != layer_) { APP->event->setSelectedWidget(nullptr); }
        layer_ = shown;
        placeholder = Groover::channelShortLabel(shown, {});
        if (module != nullptr && !editing()) {
            const std::string& name = module->channelNames[static_cast<std::size_t>(shown)];
            if (text != name) {
                text = name;
                cursor = selection = static_cast<int>(text.size());
            }
        }
        LedDisplayTextField::step();
    }

    void onChange(const ChangeEvent& e) override
    {
        if (module != nullptr) {
            std::replace(text.begin(), text.end(), '\n', ' ');
            text.resize(rack::string::UTF8CodepointPos(text, Groover::kNameLength));
            cursor = std::min(cursor, static_cast<int>(text.size()));
            selection = std::min(selection, static_cast<int>(text.size()));
            module->channelNames[static_cast<std::size_t>(layer_)] = text;
        }
        LedDisplayTextField::onChange(e);
    }

    void onAction(const ActionEvent& e) override
    {
        APP->event->setSelectedWidget(nullptr);
        e.consume(this);
    }

    void onSelect(const SelectEvent& e) override
    {
        box = kEditing;
        cursor = selection = static_cast<int>(text.size());
        LedDisplayTextField::onSelect(e);
    }

    void onDeselect(const DeselectEvent& e) override
    {
        box = kRest;
        LedDisplayTextField::onDeselect(e);
    }

    void draw(const DrawArgs& args) override
    {
        comp::drawLcdBackground(
            args.vg, box.size,
            palette::rgb(editing() ? palette::Color::black : palette::Color::lcdDarkGray));
    }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        const auto font = APP->window->loadFont(fontPath);
        if (layer == 1 && !editing()) {
            const bool hint = text.empty();
            nvgSave(args.vg);
            nvgTranslate(args.vg, box.size.x * 0.5F, box.size.y * 0.5F);
            nvgRotate(args.vg, 0.5F * static_cast<float>(M_PI));
            comp::drawLcdText(args.vg, hint ? placeholder : text, Vec(), comp::kLcdTextSize,
                              palette::rgb(palette::Color::white, hint ? 0x66U : 0xffU));
            nvgRestore(args.vg);
        }
        else if (layer == 1 && font && font->handle >= 0) {
            NVGcolor highlight = color;
            highlight.a = 0.5F;
            nvgScissor(args.vg, 0.0F, 0.0F, box.size.x, box.size.y);
            bndSetFont(font->handle);
            bndIconLabelCaret(args.vg, textOffset.x, textOffset.y, kOneLine,
                              box.size.y - 2.0F * textOffset.y, -1, color, comp::kLcdTextSize,
                              text.c_str(), highlight, std::min(cursor, selection),
                              std::max(cursor, selection));
            bndSetFont(APP->window->uiFont->handle);
            nvgResetScissor(args.vg);
        }
        Widget::drawLayer(args, layer);
    }

    int getTextPosition(Vec mousePos) override
    {
        const auto font = APP->window->loadFont(fontPath);
        if (!font || font->handle < 0) { return 0; }
        bndSetFont(font->handle);
        const int position = bndIconLabelTextPosition(
            APP->window->vg, textOffset.x, textOffset.y, kOneLine, box.size.y - 2.0F * textOffset.y,
            -1, comp::kLcdTextSize, text.c_str(), mousePos.x, mousePos.y);
        bndSetFont(APP->window->uiFont->handle);
        return position;
    }

   private:
    int layer_ = 0;
};

void appendLayerCommands(Menu* menu, Groover* groover)
{
    const int pick = groover->shownLayer();
    menu->addChild(createMenuLabel("Selected: " + groover->channelHeading(pick)));
    menu->addChild(
        createMenuItem("Copy channel", "", [groover, pick] { groover::copyLayer(groover, pick); }));
    menu->addChild(createMenuItem(
        "Paste channel", "", [groover, pick] { groover::pasteLayer(groover, pick); },
        !groover::hasCopiedLayer()));
    menu->addChild(createMenuItem(
        "Copy channel to all active channels", "",
        [groover, pick] { groover::copyLayerToAll(groover, pick); }, groover->displayVoices() < 2));
    menu->addChild(new MenuSeparator);
    menu->addChild(createMenuItem("Initialize channel", "",
                                  [groover, pick] { groover::initializeLayer(groover, pick); }));
}

struct GrooverLayerPickerWidget : rack::widget::Widget {
    explicit GrooverLayerPickerWidget(Groover* module);

    static float top(int layer)
    {
        return kNumberPadding + kPickerPitch * static_cast<float>(layer) +
               kPickerGroupGap * static_cast<float>(layer / 4);
    }

    static float middle(int layer)
    { return top(layer) + kNumberHeight * 0.5F; }

    void draw(const DrawArgs& args) override
    {
        comp::drawLcdBackground(args.vg, box.size, palette::rgb(palette::Color::lcdDarkGray));
        Widget::draw(args);
    }
};

struct GrooverLayerButton : rack::app::ParamWidget {
    void drawLayer(const DrawArgs& args, int layer) override
    {
        Widget::drawLayer(args, layer);
        if (layer != 1) { return; }
        const int index = layerIndex();
        const int voices =
            module != nullptr ? groover()->displayVoices() : groover::Preview::kVoices;
        const int shown = module != nullptr ? groover()->shownLayer() : 0;
        const float middle = GrooverLayerPickerWidget::middle(index) - box.pos.y;
        const bool red = module != nullptr && groover()->layerBlinking(index);
        const bool block = red || index == shown;
        if (block) {
            constexpr float kInset = 1.0F;
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, kInset, middle - kNumberHeight * 0.5F,
                           box.size.x - 2.0F * kInset, kNumberHeight, 1.0F);
            nvgFillColor(args.vg,
                         red ? rack::componentlibrary::SCHEME_RED : groover::themed(kLitAccent));
            nvgFill(args.vg);
        }
        comp::drawLcdText(args.vg, std::to_string(index + 1), Vec(box.size.x * 0.5F, middle),
                          comp::kLcdTextSize,
                          block            ? palette::rgb(palette::Color::lcdDarkGray)
                          : index < voices ? rack::componentlibrary::SCHEME_BLUE
                                           : palette::rgb(palette::Color::white, 0x33U));
    }

    void onButton(const ButtonEvent& e) override
    {
        ParamWidget::onButton(e);
        if (module == nullptr || e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) {
            return;
        }
        groover()->pickLayer(layerIndex());
    }

    void appendContextMenu(Menu* menu) override
    {
        if (module == nullptr) { return; }
        menu->addChild(new MenuSeparator);
        appendLayerCommands(menu, groover());
        menu->addChild(new MenuSeparator);
        appendPolyphony(menu, groover());
    }

    void onEnter(const EnterEvent& e) override
    {
        tip_.show([this] {
            return module != nullptr
                       ? Groover::channelLabel(
                             layerIndex(),
                             groover()->channelNames[static_cast<std::size_t>(layerIndex())])
                       : std::string();
        });
        Widget::onEnter(e);
    }

    void onLeave(const LeaveEvent& e) override
    {
        tip_.hide();
        Widget::onLeave(e);
    }

    void onHide(const HideEvent& e) override
    {
        tip_.hide();
        Widget::onHide(e);
    }

   private:
    groover::HoverTip tip_;

    [[nodiscard]] Groover* groover() const
    { return static_cast<Groover*>(module); }

    [[nodiscard]] int layerIndex() const
    { return paramId - Groover::PARAM_SELECT; }
};

GrooverLayerPickerWidget::GrooverLayerPickerWidget(Groover* module)
{
    box.size = Vec(kLcdHeight, top(Groover::kMaxVoices - 1) + kNumberHeight + kNumberPadding);
    float start = 0.0F;
    for (int layer = 0; layer < Groover::kMaxVoices; ++layer) {
        const float end = layer == Groover::kMaxVoices - 1
                              ? box.size.y
                              : (middle(layer) + middle(layer + 1)) * 0.5F;
        auto* button = createParam<GrooverLayerButton>(Vec(0.0F, start), module,
                                                       Groover::PARAM_SELECT + layer);
        button->box.size = Vec(kLcdHeight, end - start);
        addChild(button);
        start = end;
    }
}

struct GrooverSoloMuteSwitch : rack::app::Switch {
    static constexpr float kWidth = 10.0F;

    GrooverSoloMuteSwitch()
    { box.size = Vec(kWidth, kNumberHeight); }

    void draw(const DrawArgs& args) override
    {
        const NVGcolor unlit = palette::rgb(palette::Color::tabGray);
        drawHalf(args.vg, on() ? nvgLerpRGBA(unlit, light(), 0.4F) : unlit);
        drawLetter(args.vg, palette::Color::coolGray);
        Switch::draw(args);
    }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer == 1 && on() && channel() < static_cast<Groover*>(module)->displayVoices()) {
            drawHalf(args.vg, light());
            nvgSave(args.vg);
            nvgGlobalCompositeBlendFunc(args.vg, NVG_ONE_MINUS_DST_COLOR, NVG_ONE);
            comp::drawHalo(args, box.size.div(2.0F), 2.4F, light());
            nvgRestore(args.vg);
            drawLetter(args.vg, palette::Color::lcdDarkGray);
        }
        Switch::drawLayer(args, layer);
    }

    void onDragStart(const DragStartEvent& e) override
    {
        if (module == nullptr || e.button != GLFW_MOUSE_BUTTON_LEFT ||
            (APP->window->getMods() & RACK_MOD_MASK) != GLFW_MOD_SHIFT) {
            Switch::onDragStart(e);
            return;
        }
        groover::clearSwitches(static_cast<Groover*>(module), paramId - channel());
    }

   private:
    [[nodiscard]] bool mute() const
    { return paramId >= Groover::PARAM_MUTE; }
    [[nodiscard]] int channel() const
    { return (paramId - Groover::PARAM_SOLO) % Groover::kMaxVoices; }
    [[nodiscard]] bool on()
    {
        auto* quantity = getParamQuantity();
        return quantity != nullptr && quantity->getValue() >= 0.5F;
    }
    [[nodiscard]] NVGcolor light() const
    { return mute() ? rack::componentlibrary::SCHEME_RED : palette::rgb(palette::switchGlowGreen); }

    void drawHalf(NVGcontext* vg, NVGcolor fill) const
    {
        const float corner = mute() ? 2.0F : 0.0F;
        nvgBeginPath(vg);
        nvgRoundedRectVarying(vg, 0.0F, 0.0F, box.size.x, box.size.y, 0.0F, corner, corner, 0.0F);
        nvgFillColor(vg, fill);
        nvgFill(vg);
        nvgStrokeColor(vg, palette::rgb(palette::lcdOutline));
        nvgStrokeWidth(vg, 0.6F);
        nvgStroke(vg);
    }

    void drawLetter(NVGcontext* vg, palette::Color ink) const
    { comp::drawLcdText(vg, mute() ? "M" : "S", box.size.div(2.0F), 9.0F, palette::rgb(ink)); }
};

struct GrooverStageToggle : rack::app::Switch {
    static constexpr float kLedRadius = 2.5F;
    std::string_view title;

    void draw(const DrawArgs& args) override
    {
        Switch::draw(args);
        comp::drawSwitchLabel(args.vg, title, 3.0F * kLedRadius, box.size.y * 0.5F,
                              NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, {});
    }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer == 1) {
            NVGcontext* vg = args.vg;
            auto* quantity = getParamQuantity();
            const bool on = quantity != nullptr ? quantity->getValue() >= 0.5F
                                                : groover::Preview::control(paramId) >= 0.5F;
            const float y = box.size.y * 0.5F;
            nvgBeginPath(vg);
            nvgCircle(vg, kLedRadius, y, kLedRadius);
            if (on) {
                nvgFillColor(vg, palette::rgb(palette::switchGlowYellow));
                nvgFill(vg);
            }
            else {
                nvgStrokeColor(vg, groover::themed(palette::mutedOutline));
                nvgStrokeWidth(vg, 1.0F);
                nvgStroke(vg);
            }
        }
        rack::app::Switch::drawLayer(args, layer);
    }
};

struct GrooverSwingBypassWidget : rack::app::Switch {
    void step() override
    {
        const auto* groover = static_cast<Groover*>(module);
        setVisible(groover && groover->patternView == Groover::PatternView::Swing &&
                   !groover->multiChannel());
        Switch::step();
    }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer == 1) {
            auto* quantity = getParamQuantity();
            const bool on = quantity != nullptr && quantity->getValue() >= 0.5F;
            NVGcontext* vg = args.vg;
            nvgBeginPath(vg);
            nvgRoundedRect(vg, 0.5F, 0.5F, box.size.x - 1.0F, box.size.y - 1.0F, 3.0F);
            nvgFillColor(vg, groover::themed(palette::panelAccent, on ? 0.22F : 0.04F));
            nvgFill(vg);
            nvgStrokeColor(vg, groover::themed(on ? palette::panelAccent : palette::mutedOutline));
            nvgStrokeWidth(vg, on ? 1.2F : 0.7F);
            nvgStroke(vg);
            const float y = box.size.y * 0.5F;
            nvgBeginPath(vg);
            nvgCircle(vg, 10.0F, y, 2.5F);
            if (on) {
                nvgFillColor(vg, groover::themed(palette::panelAccent));
                nvgFill(vg);
            }
            else {
                nvgStroke(vg);
            }
            comp::drawSwitchLabel(
                vg, paramId == Groover::PARAM_SWING_BYPASS_ALL ? "Bypass all" : "Bypass",
                box.size.x * 0.5F + 4.0F, y, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, {}, 2.85F);
        }
        Switch::drawLayer(args, layer);
    }
};

constexpr struct {
    std::string_view title, picker, score, structure, grouping, tuplet, ratchet, thinning,
        expression, rotation, random;
    std::array<std::string_view, Groover::kPatternViews> views;
} kHints{
    .title =
        "Groover is a rhythm sequencer built on Clarence Barlow's metric indispensability "
        "principle.\n"
        "It splits the meter into twos and threes and ranks every position by how much it "
        "matters.\n"
        "In GROUPING, switch to SCAMP to write your own grouping.\n"
        "The ranking order follows SCAMP's extension of Barlow's measure.\n"
        "By default, the most indispensable hits are the last to disappear and can play the "
        "loudest,\n"
        "so a pattern can stay recognizable while you reshape it, or fall apart if you push it.\n"
        "\n"
        "Pipeline stages (default order):\n"
        "1. STRUCTURE: determines the meter, from which the ranking (importance) follows\n"
        "2. TUPLET: divides pulse groups into equal slots, like 3 against 2 or 5 against 2\n"
        "3. RATCHET: splits steps into 2, 3 or 4 hits\n"
        "4. THINNING: adds rests, least important first\n"
        "5. EXPRESSION: turns the steps into gates with velocity, duration and swing\n"
        "\n"
        "Across the stages:\n"
        "ROTATION: rotates the tuplets, ratchets, rests and velocities over the pattern\n"
        "RANDOM: adds variation to the stages",
    .picker =
        "Click a lit number to show and edit that channel.\n"
        "Groover is fully polyphonic: each channel plays its own pattern.\n"
        "S solos a channel and M mutes it, from the next beat; solos override mutes.\n"
        "Shift-click an S or M to clear every solo or mute.\n"
        "To play more channels, raise Polyphony in the right-click menu or, with Polyphony on "
        "Follow clock, patch a polyphonic clock.\n"
        "Each channel has its own controls; the clock, reset, CV inputs and right-click settings "
        "serve every channel.\n"
        "A mono CV controls every channel; a polyphonic CV controls each channel with its "
        "matching cable channel.",
    .score =
        "Here the loop is written as a musical score.\n"
        "A crossed-out note marks a skipped note.\n"
        "Blue bars mark the innermost groups you entered, each numbered with its size in "
        "pulses.\n"
        "Right-click the score to choose how all channels are written, for example 7/4 or 7/8. "
        "Playback stays the same.\n"
        "In the display menu, \"Show gate durations\" writes approximate gate durations and "
        "\"Show grouping bars\" switches the blue bars.",
    .structure =
        "Each clock trigger advances one beat. Beats sets the beats per bar and Bars sets the "
        "bars per pattern.\n"
        "Rate divides each beat into equal pulses. Four beats at Rate 2 give eight pulses per "
        "bar.\n"
        "How the bar divides into groups determines each pulse's rank.\n"
        "Barlow divides the meter into twos and threes.\n"
        "SCAMP starts with one group per pulse. Enter a grouping to change how the bar divides.\n"
        "Start and Length set the playback loop in whole beats.",
    .grouping =
        "Read the picked channel's bar from left to right. Wider blocks hold more pulses.\n"
        "Each row divides the groups above it, down to the pulse groups that Tuplet can replace.\n"
        "The switch beside Pulses selects Barlow (yellow) or SCAMP (blue) for this channel.\n"
        "Click the SCAMP blocks and type. Tab fills a suggestion. Enter saves. Esc cancels.\n"
        "Hear each grouping that fits at the next Sync update. Clear the field for Default.\n"
        "Dim blocks mean the grouping is saved but does not fit. Default plays until it fits "
        "again.",
    .tuplet =
        "The tuplet knob sets how many pulse groups get tuplets, lowest-ranked first.\n"
        "A pulse group's rank is the rank of its first pulse.\n"
        "Pulse groups are the innermost groups of base pulses. On Barlow, each holds two or three "
        "pulses; a group of four holds two pulse groups.\n"
        "In SCAMP, 8 gives one group of eight pulses. 8*1 gives eight groups of one pulse.\n"
        "The count LCD sets how many equal slots a tuplet has: 2 a duplet, 3 a triplet, up to 7 "
        "a septuplet.\n"
        "Each slot left whole by ratchets plays at most one gate.",
    .ratchet =
        "The ratchet knob splits a share of the eligible slots into hits.\n"
        "The count LCD sets how many equal hits a ratchet has: 2, 3 or 4.\n"
        "The two small switches above it choose which slots split first, and whether tuplet slots "
        "may split, or split first.\n"
        "Each hit plays at most one gate.",
    .thinning =
        "THINNING decides which slots play and which rest, by rank.\n"
        "You control how it selects from the ranking and where in the pipeline it acts.",
    .expression =
        "At the end of the pipeline, every slot that plays becomes a gate.\n"
        "EXPRESSION sets its velocity, duration and timing.\n"
        "Swing moves starts by clock subdivision, pulse group or rank.\n"
        "Use Bypass or Bypass all in single-channel Swing to compare with straight timing.",
    .rotation = "ROTATION rotates the tuplets, ratchets, rests and velocities over the pattern.",
    .random = "RANDOM adds variation to the stages its toggles select.",
    .views =
        {
            "The circular view shows each channel's complete pattern.\n"
            "It is the most detailed view.",
            "The timeline view shows eight beats with a shared playhead.\n"
            "Shorter loops repeat across the page; channel 1's clock sets the time.\n"
            "Click a row to pick its channel.",
            "The score view writes each channel in its own time signature.\n"
            "Click a row to pick its channel.\n"
            "Use the hamburger menu to change how the scores are written.",
            "The tree view shows each channel's metric stratification: the groups its ranks "
            "follow from.\n"
            "The branches divide the pattern into smaller and smaller groups.\n"
            "The slots hang below in time order, each box as tall as its velocity.\n"
            "The sounding slot's path to the root lights up.",
            "The polygon view shows rhythms in necklace notation, one circle per "
            "channel.\n"
            "Click a circle in the grid to pick its channel.",
            "The swing view compares each channel's starts with and without swing.\n"
            "Lines connect straight slots above to swung slots below.\n"
            "Double-click a row to see its gates and the Bypass and Bypass all buttons.",
        },
};

void drawHintMark(NVGcontext* vg, float size)
{
    const float radius = size * 0.5F;
    nvgBeginPath(vg);
    nvgCircle(vg, radius, radius, radius - 0.5F);
    nvgStrokeColor(vg, palette::rgb(palette::panelText.forTheme(currentTheme())));
    nvgStrokeWidth(vg, 0.8F);
    nvgStroke(vg);
    comp::drawSwitchLabel(vg, "?", radius, radius, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE,
                          comp::fontSemiBold(), size * 0.75F * 25.4F / 75.0F);
}

struct GrooverHintWidget : rack::widget::OpaqueWidget {
    bool off = false;

    std::string_view hint;

    GrooverHintWidget(std::string_view hint, Vec pos) : hint(hint)
    {
        box.pos = pos;
        box.size = Vec(kHintSize, kHintSize);
    }

    void step() override
    {
        visible = !hideHints && !off;
        if (!visible) { tip_.hide(); }
        OpaqueWidget::step();
    }

    void draw(const DrawArgs& args) override
    { drawHintMark(args.vg, box.size.x); }

    void onEnter(const EnterEvent&) override
    {
        tip_.show([this] { return std::string(hint); });
    }

    void onLeave(const LeaveEvent&) override
    { tip_.hide(); }

   private:
    groover::HoverTip tip_;
};

constexpr std::array<std::pair<std::string_view, std::string_view>, 26> kGlossary{{
    {"Bar",
     "A metric unit with a fixed beat count, set by Beats per bar. Bars per pattern sets how "
     "many bars a pattern has."},
    {"Beat",
     "Groover's clock unit: each clock trigger advances one beat. Beats per bar sets how many "
     "make up a bar, and Rate divides each beat into equal pulses. Tuplets and ratchets change "
     "how that time is divided into slots; the number of beats stays the same."},
    {"Eligible slot",
     "A slot that the ratchet knob may split: Tuplet slots allows it and, with Thinning "
     "position at Before tuplets or After tuplets, THINNING keeps it. Ratchet amount counts "
     "only these slots."},
    {"Gate", "A high interval of the gate output."},
    {"Grouping",
     "In SCAMP, a channel's choice of how the bar's base pulses are organized into groups at "
     "one or more metric levels. By default, each pulse forms its own group. Barlow derives the "
     "metric hierarchy from the meter."},
    {"Hit", "One of the final slots a ratchet splits a slot into. A hit can still be skipped."},
    {"Metric indispensability",
     "Clarence Barlow's measure of a pulse's relevance within a metric stratification. Higher "
     "values mean more indispensable; Groover calls this rank."},
    {"Metric stratification",
     "A meter's levels of groups, from the bar down to the pulses. Six pulses can split as 2+2+2 "
     "(as in 3/4) or 3+3 (as in 6/8)."},
    {"Pattern",
     "The complete composed structure of Bars per pattern × Beats per bar beats, including every "
     "slot and rest."},
    {"Pipeline",
     "The order in which Groover builds a pattern, one stage after another: STRUCTURE, "
     "GROUPING, TUPLET, RATCHET, THINNING and EXPRESSION. THINNING can move before tuplets or "
     "before ratchets."},
    {"Play probability",
     "A slot's rank-based probability of passing Skip while the loop has skips available. Once the "
     "skip allowance is used up, Skip suppresses no more slots in that loop."},
    {"Playback loop",
     "The span of the pattern selected by Playback start and Playback length in whole beats, "
     "repeated during playback. It can wrap across the pattern's end. At Playback start 0% and "
     "Playback length 100% it is the whole pattern."},
    {"Pre-ratcheting", "After tuplets, before ratchets split slots further."},
    {"Pulse",
     "An equal part of a beat, set by Rate, as in counting 1-and 2-and at Rate 2, or 1-and-a "
     "2-and-a at Rate 3. A pulse that tuplets and ratchets leave whole is one slot, which plays at "
     "most one gate."},
    {"Pulse group",
     "An innermost group of base pulses. It determines the span over which tuplets and "
     "group-based swing act: part of a beat, one beat or several beats. In Barlow, it contains "
     "two or three pulses. In SCAMP, it can span anything from a single pulse to the whole bar."},
    {"Rank",
     "Groover's short name for metric indispensability. The n slots of a ranking hold ranks 0 "
     "to n - 1; the downbeat holds the highest."},
    {"Ratchet",
     "An equal subdivision of a slot into final slots called ratchet hits. A hit can still be "
     "skipped."},
    {"Rest",
     "A slot left silent by Density and Ceiling, retained in the pattern. In score notation, a "
     "rest can also mark the silent part of a slot after its gate ends."},
    {"Selected slot", "A slot that Density and Ceiling let play. Skip can still suppress it."},
    {"Skip",
     "Suppression of a selected slot by a random decision during playback, subject to the loop's "
     "skip allowance."},
    {"Skip allowance",
     "The maximum skips allowed in one playback loop: the expected number of skips, rounded up."},
    {"Skipped slot",
     "A selected slot suppressed by Skip during playback, distinct from a rest left by Density and "
     "Ceiling."},
    {"Slot",
     "One place in the rhythm: it plays one gate, rests or is skipped. A ratchet splits a slot "
     "into quicker slots, called hits."},
    {"Stage",
     "One phase of the pipeline: STRUCTURE, GROUPING, TUPLET, RATCHET, THINNING or EXPRESSION. "
     "Random rank's toggles pick which stages read the shuffled ranking."},
    {"Stratum", "One level of metric stratification."},
    {"Tuplet",
     "An equal division of a pulse group's full span into the selected number of slots, "
     "replacing its original division."},
}};

struct GrooverDefinitionWidget : rack::widget::Widget {
    static constexpr float kWidth = 280.0F;
    static constexpr float kPadding = 6.0F;
    std::string_view text;

    explicit GrooverDefinitionWidget(std::string_view text) : text(text)
    { box.size.x = kWidth; }

    void step() override
    {
        NVGcontext* vg = APP->window->vg;
        std::array<float, 4> bounds{};
        nvgSave(vg);
        setFont(vg);
        nvgTextBoxBounds(vg, 0.0F, 0.0F, kWidth - 2.0F * kPadding, text.data(),
                         text.data() + text.size(), bounds.data());
        nvgRestore(vg);
        box.size.y = bounds[3] - bounds[1] + 2.0F * kPadding;
        Widget::step();
    }

    void draw(const DrawArgs& args) override
    {
        setFont(args.vg);
        nvgFillColor(args.vg, bndGetTheme()->menuTheme.textColor);
        nvgTextBox(args.vg, kPadding, kPadding, kWidth - 2.0F * kPadding, text.data(),
                   text.data() + text.size());
    }

   private:
    static void setFont(NVGcontext* vg)
    {
        nvgFontFaceId(vg, APP->window->uiFont->handle);
        nvgFontSize(vg, 13.0F);
        nvgTextLineHeight(vg, 1.2F);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    }
};

struct GrooverHelpButtonWidget : rack::widget::OpaqueWidget {
    void draw(const DrawArgs& args) override
    { drawHintMark(args.vg, box.size.x); }

    void onButton(const ButtonEvent& e) override
    {
        if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) { return; }
        e.consume(this);
        Menu* menu = rack::createMenu();
        menu->addChild(rack::createMenuLabel("Help"));
        menu->addChild(new MenuSeparator);
        appendHints(menu);
        menu->addChild(new MenuSeparator);
        menu->addChild(createSubmenuItem("Glossary", "", [](Menu* glossary) {
            for (const auto& [term, definition] : kGlossary) {
                glossary->addChild(
                    createSubmenuItem(std::string(term), "", [definition](Menu* entry) {
                        entry->addChild(new GrooverDefinitionWidget(definition));
                    }));
            }
        }));
        const auto* panel = getAncestorOfType<rack::app::ModuleWidget>();
        groover::appendLegend(
            menu, panel != nullptr ? dynamic_cast<const Groover*>(panel->module) : nullptr);
    }
};

struct GrooverDisplayMenuButtonWidget : rack::widget::OpaqueWidget {
    groover::GrooverPatternWidget* display = nullptr;

    void draw(const DrawArgs& args) override
    {
        const float size = box.size.x;
        nvgBeginPath(args.vg);
        for (const float y : {0.25F, 0.5F, 0.75F}) {
            nvgMoveTo(args.vg, size * 0.1F, size * y);
            nvgLineTo(args.vg, size * 0.9F, size * y);
        }
        nvgStrokeColor(args.vg, palette::rgb(palette::panelText.forTheme(currentTheme())));
        nvgStrokeWidth(args.vg, 1.2F);
        nvgLineCap(args.vg, NVG_ROUND);
        nvgStroke(args.vg);
    }

    void onButton(const ButtonEvent& e) override
    {
        if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) { return; }
        e.consume(this);
        display->openMenu();
    }
};

struct GrooverViewSwitchWidget : rack::widget::OpaqueWidget {
    static constexpr float kPad = 2.2F;
    static constexpr float kGap = 3.0F;
    static constexpr float kDim = 0.38F;
    static constexpr float kGlyph = kLcdHeight;
    static constexpr float kWidth =
        static_cast<float>(Groover::kPatternViews) * (kGlyph + kGap) - kGap + 2.0F * kPad;
    static constexpr float kHeight = kGlyph + 2.0F * kPad;
    Groover* module = nullptr;

    void draw(const DrawArgs& args) override
    {
        NVGcontext* vg = args.vg;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, 0.5F, 0.5F, box.size.x - 1.0F, box.size.y - 1.0F, 3.0F);
        nvgStrokeColor(vg, groover::themed(palette::panelText, kDim));
        nvgStrokeWidth(vg, 0.75F);
        nvgStroke(vg);
        nvgLineCap(vg, NVG_ROUND);
        nvgLineJoin(vg, NVG_ROUND);
        const auto shown = module != nullptr ? module->patternView : Groover::PatternView::Circular;
        for (int i = 0; i < Groover::kPatternViews; ++i) {
            const auto view = static_cast<Groover::PatternView>(i);
            const NVGcolor ink = groover::themed(palette::panelText, view == shown ? 1.0F : kDim);
            nvgStrokeColor(vg, ink);
            nvgFillColor(vg, ink);
            nvgSave(vg);
            nvgTranslate(vg, kPad + (kGlyph + kGap) * static_cast<float>(i), kPad);
            drawGlyph(vg, view);
            nvgRestore(vg);
        }
    }

    void onButton(const ButtonEvent& e) override
    {
        if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT || module == nullptr) {
            return;
        }
        e.consume(this);
        module->patternView = groover::viewAt(e.pos.x, kPad, kGap, kGlyph);
    }

    void onHover(const HoverEvent& e) override
    {
        OpaqueWidget::onHover(e);
        hovered_ = groover::viewAt(e.pos.x, kPad, kGap, kGlyph);
    }

    void onEnter(const EnterEvent&) override
    {
        tip_.show([this] {
            const auto& view = Groover::kViews[static_cast<std::size_t>(hovered_)];
            return std::string(view.name) + " (double-click the pattern for one or all channels)";
        });
    }

    void onLeave(const LeaveEvent&) override
    { tip_.hide(); }

   private:
    groover::HoverTip tip_;
    Groover::PatternView hovered_ = Groover::PatternView::Circular;

    static void drawGlyph(NVGcontext* vg, Groover::PatternView view)
    {
        if (view == Groover::PatternView::Circular) {
            const Vec c(0.5F * kGlyph, 0.5F * kGlyph);
            nvgBeginPath(vg);
            nvgCircle(vg, c.x, c.y, 1.7F);
            nvgStrokeWidth(vg, 1.0F);
            nvgStroke(vg);
            const auto wedge = [vg, c](float from, float to, float outer) {
                nvgBeginPath(vg);
                nvgArc(vg, c.x, c.y, outer, nvgDegToRad(from), nvgDegToRad(to), NVG_CW);
                nvgArc(vg, c.x, c.y, 2.9F, nvgDegToRad(to), nvgDegToRad(from), NVG_CCW);
                nvgClosePath(vg);
                nvgFill(vg);
            };
            wedge(-75.0F, -15.0F, 5.9F);
            wedge(35.0F, 80.0F, 4.9F);
            wedge(140.0F, 215.0F, 5.4F);
            return;
        }
        if (view == Groover::PatternView::Swing) {
            constexpr struct {
                float straight;
                float swung;
            } kOnsets[]{{1.2F, 1.2F}, {6.2F, 8.5F}, {11.2F, 11.2F}};
            nvgBeginPath(vg);
            for (const auto& onset : kOnsets) {
                nvgCircle(vg, onset.straight, 1.8F, 1.1F);
            }
            nvgFill(vg);
            nvgBeginPath(vg);
            for (const auto& onset : kOnsets) {
                nvgMoveTo(vg, onset.straight, 1.8F);
                nvgLineTo(vg, onset.swung, 8.0F);
                nvgLineTo(vg, onset.swung, 10.8F);
            }
            nvgStrokeWidth(vg, 1.25F);
            nvgStroke(vg);
            return;
        }
        if (view == Groover::PatternView::Polygon) {
            const Vec c(0.5F * kGlyph, 0.5F * kGlyph);
            constexpr float kRadius = 5.4F;
            nvgBeginPath(vg);
            nvgMoveTo(vg, c.x, c.y - kRadius);
            for (const float degrees : {15.0F, 150.0F}) {
                nvgLineTo(vg, c.x + kRadius * std::cos(nvgDegToRad(degrees)),
                          c.y + kRadius * std::sin(nvgDegToRad(degrees)));
            }
            nvgClosePath(vg);
            nvgSave(vg);
            nvgGlobalAlpha(vg, 0.4F);
            nvgFill(vg);
            nvgRestore(vg);
            nvgStrokeWidth(vg, 0.9F);
            nvgStroke(vg);
            nvgBeginPath(vg);
            nvgCircle(vg, c.x, c.y, kRadius);
            nvgStroke(vg);
            return;
        }
        if (view == Groover::PatternView::Tree) {
            nvgBeginPath(vg);
            nvgCircle(vg, 6.2F, 1.8F, 1.3F);
            nvgFill(vg);
            nvgBeginPath(vg);
            for (const float x : {3.2F, 9.2F}) {
                nvgMoveTo(vg, 6.2F, 1.8F);
                nvgLineTo(vg, x, 6.2F);
            }
            for (const float x : {1.2F, 5.2F}) {
                nvgMoveTo(vg, 3.2F, 6.2F);
                nvgLineTo(vg, x, 10.8F);
            }
            for (const float x : {7.2F, 9.2F, 11.2F}) {
                nvgMoveTo(vg, 9.2F, 6.2F);
                nvgLineTo(vg, x, 10.8F);
            }
            nvgStrokeWidth(vg, 1.0F);
            nvgStroke(vg);
            return;
        }
        if (view == Groover::PatternView::Score) {
            nvgBeginPath(vg);
            for (const float x : {2.9F, 8.5F}) {
                nvgEllipse(vg, x, 9.9F, 1.9F, 1.4F);
                nvgRect(vg, x + 1.1F, 2.2F, 0.9F, 7.7F);
            }
            nvgRect(vg, 4.0F, 2.2F, 6.5F, 1.8F);
            nvgFill(vg);
            return;
        }
        nvgBeginPath(vg);
        nvgMoveTo(vg, 1.0F, 9.4F);
        nvgLineTo(vg, 11.4F, 9.4F);
        nvgMoveTo(vg, 9.6F, 7.6F);
        nvgLineTo(vg, 11.4F, 9.4F);
        nvgLineTo(vg, 9.6F, 11.2F);
        nvgMoveTo(vg, 5.8F, 1.2F);
        nvgLineTo(vg, 5.8F, 5.0F);
        nvgQuadTo(vg, 5.8F, 6.2F, 7.0F, 6.2F);
        nvgMoveTo(vg, 4.3F, 2.7F);
        nvgLineTo(vg, 7.3F, 2.7F);
        nvgStrokeWidth(vg, 1.2F);
        nvgStroke(vg);
    }
};

struct GrooverViewTitleWidget : rack::widget::TransparentWidget {
    static constexpr float kSize = 11.5F;
    const Groover* module = nullptr;

    void draw(const DrawArgs& args) override
    {
        const auto font = comp::fontOrbitron();
        if (!font) { return; }
        const auto shown = module != nullptr ? module->patternView : Groover::PatternView::Circular;
        std::string name(Groover::kViews[static_cast<std::size_t>(shown)].name);
        std::transform(name.begin(), name.end(), name.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        name += ' ';
        NVGcontext* vg = args.vg;
        nvgFontSize(vg, kSize);
        nvgFontFaceId(vg, font->handle);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
        const float baseline = box.size.y * 0.5F + kSize * 0.36F;
        nvgFillColor(vg, groover::themed(palette::panelText));
        const float x = nvgText(vg, 0.0F, baseline, name.c_str(), nullptr);
        nvgFillColor(vg, groover::themed(palette::panelText, GrooverViewSwitchWidget::kDim));
        nvgText(vg, x, baseline, "VIEW", nullptr);
    }
};

struct GrooverFlapHandleWidget : rack::widget::OpaqueWidget {
    bool* flap = nullptr;
    bool left = false;
    bool open = false;

    GrooverFlapHandleWidget(bool* flap, bool left) : flap(flap), left(left)
    { box = Rect(0.0F, kHandleTop, kHandleWidth, kHandleHeight); }

    void draw(const DrawArgs& args) override
    {
        constexpr float kRadius = 3.0F;
        constexpr float kInset = 0.5F;
        NVGcontext* vg = args.vg;
        const float width = box.size.x;
        const float height = box.size.y;
        if (left) {
            nvgTranslate(vg, width, 0.0F);
            nvgScale(vg, -1.0F, 1.0F);
        }
        nvgBeginPath(vg);
        nvgMoveTo(vg, width, kInset);
        nvgArcTo(vg, kInset, kInset, kInset, height - kInset, kRadius);
        nvgArcTo(vg, kInset, height - kInset, width, height - kInset, kRadius);
        nvgLineTo(vg, width, height - kInset);
        strokeHairline(vg);
        constexpr float kChevronWidth = 2.5F;
        constexpr float kChevronHeight = 3.5F;
        const float tip = width * 0.5F + (open ? -kChevronWidth : kChevronWidth) * 0.5F;
        const float back = tip + (open ? kChevronWidth : -kChevronWidth);
        nvgBeginPath(vg);
        nvgMoveTo(vg, back, height * 0.5F - kChevronHeight);
        nvgLineTo(vg, tip, height * 0.5F);
        nvgLineTo(vg, back, height * 0.5F + kChevronHeight);
        nvgStrokeColor(vg, palette::rgb(palette::panelText.forTheme(currentTheme())));
        nvgStrokeWidth(vg, 1.0F);
        nvgLineCap(vg, NVG_ROUND);
        nvgLineJoin(vg, NVG_ROUND);
        nvgStroke(vg);
    }

    void onButton(const ButtonEvent& e) override
    {
        if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT || flap == nullptr) {
            return;
        }
        e.consume(this);
        *flap = !open;
    }
};

struct GrooverGroupHeaderWidget : rack::widget::Widget {
    std::string_view text;
    bool trailing;

    GrooverGroupHeaderWidget(std::string_view text,
                             std::string_view hint,
                             float x,
                             float baselineY,
                             float right,
                             bool trailing)
        : text(text), trailing(trailing)
    {
        box.size =
            rack::math::Vec(std::max(right - x, 120.0F), kHeaderHeight * 0.65F + kHintSize * 0.5F);
        box.pos = rack::math::Vec(x, baselineY - kHeaderHeight);
        lineEnd_ = right - x;
        if (!hint.empty()) {
            hint_ = new GrooverHintWidget(hint, Vec(trailing ? 0.0F : lineEnd_ - kHintSize,
                                                    kHeaderHeight * 0.65F - kHintSize * 0.5F));
            addChild(hint_);
        }
    }

    void draw(const DrawArgs& args) override
    {
        drawLine(args.vg);
        Widget::draw(args);
    }

   private:
    void drawLine(NVGcontext* vg)
    {
        const bool marked = hint_ != nullptr && hint_->visible;
        const float gap = rack::mm2px(0.5F);
        if (!trailing) {
            drawGroupHeader(vg, text, kHeaderHeight, marked ? hint_->box.pos.x - gap : lineEnd_);
            return;
        }
        comp::drawSwitchLabel(vg, text, lineEnd_, kHeaderHeight,
                              NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE, {});
        const auto font = comp::fontOrbitron();
        if (!font) { return; }
        nvgSave(vg);
        nvgFontSize(vg, kHeaderHeight);
        nvgFontFaceId(vg, font->handle);
        const float textLeft = lineEnd_ - nvgTextBounds(vg, 0.0F, 0.0F, text.data(),
                                                        text.data() + text.size(), nullptr);
        nvgBeginPath(vg);
        nvgMoveTo(vg, marked ? kHintSize + gap : 0.0F, kHeaderHeight * 0.65F);
        nvgLineTo(vg, textLeft - rack::mm2px(1.0F), kHeaderHeight * 0.65F);
        strokeHairline(vg);
        nvgRestore(vg);
    }

    float lineEnd_ = 0.0F;
    GrooverHintWidget* hint_ = nullptr;
};

struct GrooverDashedDividerWidget : rack::widget::Widget {
    GrooverDashedDividerWidget(float x, float top, float bottom)
    {
        box.pos = rack::math::Vec(x - 1.0F, top);
        box.size = rack::math::Vec(2.0F, bottom - top);
    }

    void draw(const DrawArgs& args) override
    {
        constexpr float kDash = 2.0F;
        nvgBeginPath(args.vg);
        for (float y = 0.0F; y < box.size.y; y += 2.0F * kDash) {
            nvgMoveTo(args.vg, 1.0F, y);
            nvgLineTo(args.vg, 1.0F, std::min(y + kDash, box.size.y));
        }
        strokeHairline(args.vg);
    }
};

struct GrooverOrderArrowWidget : rack::widget::Widget {
    static constexpr float kHead = 2.5F;
    static constexpr float kDotPitch = 2.5F;
    const groover::DisplayFrame& frame;
    std::array<float, 3> gaps;

    rack::math::Vec from;
    float tip;
    float lane;

    GrooverOrderArrowWidget(const groover::DisplayFrame& shown,
                            std::array<float, 3> gapXs,
                            rack::math::Vec switchFoot,
                            float tipY,
                            float laneY)
        : frame(shown), gaps(gapXs)
    {
        const float top = std::min(switchFoot.y, tipY);
        box.pos = rack::math::Vec(0.0F, top);
        box.size = rack::math::Vec(switchFoot.x + 1.0F, laneY - top + 1.0F);
        from = switchFoot.minus(box.pos);
        tip = tipY - top;
        lane = laneY - top;
    }

    void draw(const DrawArgs& args) override
    {
        NVGcontext* vg = args.vg;
        const float x = gaps[static_cast<std::size_t>(frame.drawn().params.thinningPosition)];
        const auto dots = [vg](rack::math::Vec a, rack::math::Vec b) {
            const rack::math::Vec step = b.minus(a).normalize().mult(kDotPitch);
            const int count = static_cast<int>(a.minus(b).norm() / kDotPitch);
            for (int i = 0; i <= count; ++i) {
                const rack::math::Vec dot = a.plus(step.mult(static_cast<float>(i)));
                nvgMoveTo(vg, dot.x, dot.y);
                nvgLineTo(vg, dot.x + step.x * 0.4F, dot.y + step.y * 0.4F);
            }
        };
        nvgBeginPath(vg);
        dots(from, {from.x, lane});
        dots({from.x, lane}, {x, lane});
        dots({x, lane}, {x, tip});
        nvgMoveTo(vg, x - kHead, tip + kHead);
        nvgLineTo(vg, x, tip);
        nvgLineTo(vg, x + kHead, tip + kHead);
        strokeHairline(vg);
    }
};

struct GrooverSelectionLineWidget : rack::widget::Widget {
    const groover::DisplayFrame& frame;

    GrooverSelectionLineWidget(const groover::DisplayFrame& shown, float x, float top, float bottom)
        : frame(shown)
    {
        box.pos = rack::math::Vec(x - 2.0F, top);
        box.size = rack::math::Vec(4.0F, bottom - top);
    }

    void draw(const DrawArgs& args) override
    {
        NVGcontext* vg = args.vg;
        const float x = box.size.x * 0.5F;
        nvgBeginPath(vg);
        nvgMoveTo(vg, x, 0.0F);
        nvgLineTo(vg, x, box.size.y);
        nvgStrokeColor(vg, groover::themed(palette::mutedOutline));
        nvgStrokeWidth(vg, 1.0F);
        nvgStroke(vg);
    }

    void drawLayer(const DrawArgs& args, int layer) override
    {
        if (layer != 1) { return; }
        const auto window = groover::selectionWindow(frame.drawn().marks);
        if (!window) { return; }
        NVGcontext* vg = args.vg;
        const float top = window->top * box.size.y;
        const float height = window->size * box.size.y;
        const NVGcolor light = groover::themed(kLitAccent);
        const float halo = rack::settings::haloBrightness;
        if (!args.fb && halo > 0.0F) {
            constexpr float kReach = 3.0F;
            nvgSave(vg);
            nvgGlobalCompositeBlendFunc(vg, NVG_ONE_MINUS_DST_COLOR, NVG_ONE);
            nvgBeginPath(vg);
            nvgRect(vg, -kReach, top - kReach, box.size.x + 2.0F * kReach, height + 2.0F * kReach);
            nvgFillPaint(vg, nvgBoxGradient(vg, 0.0F, top, box.size.x, height, 1.0F, 2.0F * kReach,
                                            rack::color::mult(light, halo), palette::transparent));
            nvgFill(vg);
            nvgRestore(vg);
        }
        nvgBeginPath(vg);
        nvgRoundedRect(vg, 0.0F, top, box.size.x, height, 1.0F);
        nvgFillColor(vg, light);
        nvgFill(vg);
    }
};

struct GrooverWidget : ChainModuleWidget {
    explicit GrooverWidget(Groover* module)
        : ChainModuleWidget("Groover", module),
          preview_(module == nullptr ? std::make_unique<groover::DisplayFrame>() : nullptr),
          frame_(module != nullptr ? module->frame() : *preview_)
    {
        content_ = new rack::widget::Widget;
        content_->box.size = Vec(panelWidth(true, true), box.size.y);
        addChild(content_);
        flap_ = new rack::widget::Widget;
        flap_->box = Rect(kPickerWidth + kMainWidth, 0.0F, kFlapWidth, box.size.y);
        content_->addChild(flap_);
        zoom_ = new rack::widget::ZoomWidget;
        display_ = new groover::GrooverPatternWidget(module, frame_);
        display_->addSwingControls(
            createParam<GrooverLayerControlWidget<GrooverSwingBypassWidget>>(
                Vec(), module, Groover::PARAM_SWING_BYPASS),
            createParam<GrooverSwingBypassWidget>(Vec(), module, Groover::PARAM_SWING_BYPASS_ALL));
        placeDisplay(module);
        zoom_->addChild(display_);
        flap_->addChild(zoom_);
        auto* menu = new GrooverDisplayMenuButtonWidget;
        menu->display = display_;
        menu->box.size = Vec(kNameSize.y, kNameSize.y);
        menu->box.pos =
            Vec(kFlapWidth - kMargin - 16.0F - kNameSize.y, kPickerY - kNameSize.y * 0.5F);
        flap_->addChild(menu);
        constexpr float kViewGap = 5.0F;
        auto* view = new GrooverViewSwitchWidget;
        view->module = module;
        view->box.size = Vec(GrooverViewSwitchWidget::kWidth, GrooverViewSwitchWidget::kHeight);
        view->box.pos = Vec(menu->box.pos.x - kViewGap - view->box.size.x,
                            menu->box.pos.y - GrooverViewSwitchWidget::kPad);
        flap_->addChild(view);
        constexpr float kHintGap = 4.0F;
        viewHint_ = new GrooverHintWidget(
            kHints.views[static_cast<std::size_t>(Groover::PatternView::Circular)],
            Vec(kFlapMargin, kPickerY - kHintSize * 0.5F));
        flap_->addChild(viewHint_);
        auto* title = new GrooverViewTitleWidget;
        title->module = module;
        const float titleLeft = kFlapMargin + kHintSize + kHintGap;
        title->box = Rect(titleLeft, kPickerY - kNameSize.y * 0.5F,
                          view->box.pos.x - kViewGap - titleLeft, kNameSize.y);
        flap_->addChild(title);
        pickerHandle_ =
            new GrooverFlapHandleWidget(module != nullptr ? &module->pickerOpen : nullptr, true);
        addChild(pickerHandle_);
        flapHandle_ =
            new GrooverFlapHandleWidget(module != nullptr ? &module->flapOpen : nullptr, false);
        addChild(flapHandle_);

        auto* help = new GrooverHelpButtonWidget;
        help->box.size = Vec(kNameSize.y, kNameSize.y);
        help->box.pos = Vec(kPickerWidth + kMainWidth - 2.0F * kMargin - kNameSize.y,
                            kPickerY - kNameSize.y * 0.5F);
        content_->addChild(help);
        content_->addChild(new GrooverHintWidget(
            kHints.title, Vec(kTitleRight + kHintGap, kPickerY - kHintSize * 0.5F)));
        scoreHint_ = new GrooverHintWidget(kHints.score, Vec());
        flap_->addChild(scoreHint_);

        const float lineEnd = controlX(6) + kPortRadius;
        const float structureEnd = controlX(3) + kKnobRadius;
        addGroup("STRUCTURE", kHints.structure, kLeft, kStructureY, structureEnd);
        const float structure = kStructureY + kHeaderGap;
        constexpr float kCellPitch = 15.0F;
        constexpr float kCellX = kLeft + 37.0F;
        const float cellsTop = structure + kJackGap * 0.5F - 2.0F - kCellPitch;
        const auto addStacked = [&](int row, int param, int subxInput, std::string_view title) {
            const float y = cellsTop + kCellPitch * static_cast<float>(row);
            content_->addChild(new GrooverCellLabel(title, kLeft, y));
            addCell(kCellX, y, param, subxInput);
        };
        addStacked(0, Groover::PARAM_BEATS, SubX::INPUT_BEATS_CV, "beats");
        addStacked(1, Groover::PARAM_BARS, SubX::INPUT_BARS_CV, "bars");
        addStacked(2, Groover::PARAM_RATE, SubX::INPUT_RATE_CV, "rate");
        addKnob(controlX(2), structure, Groover::PARAM_START, "start", Groover::INPUT_START_CV);
        addKnob(controlX(3), structure, Groover::PARAM_LENGTH, "length", Groover::INPUT_LENGTH_CV);
        const float groupingX = structureEnd + kHeaderSpace;
        addGroup("GROUPING", kHints.grouping, groupingX, kStructureY, lineEnd);
        const float groupingTop = structure - kKnobRadius;
        constexpr float kSwitchRadius = 5.75F;
        content_->addChild(createParamCentered<GrooverLayerControlWidget<comp::RoundModeSwitch>>(
            Vec(lineEnd - kSwitchRadius, groupingTop - kSwitchRadius - 1.0F), module,
            Groover::PARAM_GROUPING_MODE));
        content_->addChild(new groover::GrooverGroupingWidget(
            module, frame_,
            Rect(groupingX, groupingTop, lineEnd - groupingX,
                 structure + kJackGap + kPortRadius - groupingTop)));
        const auto dividers = [this](float y, std::initializer_list<float> xs) {
            for (const float x : xs) {
                content_->addChild(
                    new GrooverDashedDividerWidget(x, y - kKnobRadius, y + kJackGap + kPortRadius));
            }
        };

        const float tuplet = kTupletY + kHeaderGap;
        const auto middleX = [](int column) {
            return (controlX(1) + sideX(0)) * 0.5F +
                   kColumnPitch * (static_cast<float>(column) - 0.5F);
        };
        const auto addCount = [&](float x, std::string_view name, int param, int subxInput) {
            const float row = tuplet + kJackGap;
            const float bottom = row - kCellSize.y * 0.5F - 1.0F;
            const float line = rack::mm2px(comp::kSwitchLabelSizeMm);
            for (const auto& [text, y] : {std::pair{name, bottom - line}, {"count", bottom}}) {
                content_->addChild(
                    new GrooverCellLabel(text, x, y, NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM));
            }
            addCell(x, row, param, subxInput);
        };
        addGroup("TUPLET", kHints.tuplet, kLeft, kTupletY, controlX(1) + kKnobRadius);
        addKnob(controlX(0), tuplet, Groover::PARAM_TUPLET, "tuplet", Groover::INPUT_TUPLET_CV);
        addCount(controlX(1), "tuplet", Groover::PARAM_TUPLET_COUNT, SubX::INPUT_TUPLET_COUNT_CV);

        addGroup("RATCHET", kHints.ratchet, middleX(0) - kMargin, kTupletY,
                 middleX(1) + kKnobRadius);
        addKnob(middleX(0), tuplet, Groover::PARAM_RATCHET, "ratch.", Groover::INPUT_RATCHET_CV);
        addCount(middleX(1), "ratch.", Groover::PARAM_RATCHET_COUNT, SubX::INPUT_RATCHET_COUNT_CV);
        content_->addChild(createParamCentered<GrooverLayerControlWidget<comp::RoundModeSwitch>>(
            Vec(middleX(1) - 7.5F, tuplet - 13.0F), module, Groover::PARAM_RATCHET_HIGHEST));
        content_->addChild(
            createParamCentered<GrooverLayerControlWidget<comp::RoundTriColorSwitch>>(
                Vec(middleX(1) + 7.5F, tuplet - 13.0F), module, Groover::PARAM_TUPLET_SLOTS));

        const float ceilingX = lineEnd - kKnobRadius;
        const float densityX = ceilingX - kColumnPitch;
        const float barX = densityX - kKnobRadius - 7.5F;
        const float rowFoot = tuplet + kJackGap + kPortRadius;
        addGroup("THINNING", kHints.thinning, barX, kTupletY, lineEnd);
        const Vec orderSwitch((densityX + ceilingX) * 0.5F, tuplet + kJackGap * 0.5F);
        content_->addChild(
            createParamCentered<GrooverLayerControlWidget<comp::RoundTriColorSwitch>>(
                orderSwitch, module, Groover::PARAM_THINNING_POSITION));
        content_->addChild(
            new GrooverSelectionLineWidget(frame_, barX, tuplet - kKnobRadius, rowFoot));
        addKnob(densityX, tuplet, Groover::PARAM_DENSITY, "dens.", Groover::INPUT_DENSITY_CV);
        addKnob(ceilingX, tuplet, Groover::PARAM_CEILING, "ceil.", Groover::INPUT_CEILING_CV);
        const float cellRight = kCellWidth * 0.5F;
        content_->addChild(new GrooverOrderArrowWidget(
            frame_,
            {kLeft - 2.0F, (controlX(1) + cellRight + middleX(0) - kKnobRadius) * 0.5F,
             (middleX(1) + cellRight + barX) * 0.5F},
            orderSwitch.plus(Vec(0.0F, kSwitchRadius + 1.5F)), rowFoot - 10.0F,
            rowFoot + kSectionGap * 0.5F));

        addGroup("EXPRESSION", kHints.expression, kLeft, kExpressionY, lineEnd);
        const float expression = kExpressionY + kHeaderGap;
        addKnob(controlX(0), expression, Groover::PARAM_BASE_VELOCITY, "velo.",
                Groover::INPUT_BASE_VELOCITY_CV);
        addKnob(controlX(1), expression, Groover::PARAM_VELOCITY_DEPTH, "var.",
                Groover::INPUT_VELOCITY_DEPTH_CV);
        addKnob(controlX(2), expression, Groover::PARAM_DURATION, "dur.",
                Groover::INPUT_DURATION_CV);
        addKnob(controlX(3), expression, Groover::PARAM_DURATION_SPREAD, "var.",
                Groover::INPUT_DURATION_SPREAD_CV);
        addKnob(controlX(4), expression, Groover::PARAM_SWING, "swing", Groover::INPUT_SWING_CV);
        auto* swingMode = createParamCentered<GrooverLayerControlWidget<comp::SixSwitch>>(
            Vec(controlX(5), expression + kJackGap * 0.5F), module, Groover::PARAM_SWING_MODE);
        if (!module) { swingMode->showPreview(1); }
        swingMode->labels = {"1 beat", "1/2 beat", "1/4 beat", "first", "inside", "rank"};
        content_->addChild(swingMode);
        const float varDividerX = controlX(2) - kColumnPitch * 0.5F;
        dividers(expression, {varDividerX, controlX(4) - kColumnPitch * 0.5F});
        content_->addChild(createParamCentered<GrooverLayerControlWidget<comp::RoundModeSwitch>>(
            Vec(varDividerX, expression + (kJackGap + kPortRadius - kKnobRadius) * 0.5F), module,
            Groover::PARAM_VARIATION_RANGE));

        const auto smallX = [](int column) {
            return controlX(0) + kSmallPitch * static_cast<float>(column) +
                   (column >= 4 ? kGroupSpace : 0.0F);
        };
        addGroup("ROTATION", kHints.rotation, kLeft, kRotationY, smallX(3) + kPortRadius);
        const float rotation = kRotationY + kHeaderGap - (kKnobRadius - kSmallKnobRadius);
        addKnob<comp::SingleKnob>(smallX(0), rotation, Groover::PARAM_TUPLET_ROTATION, "tup.",
                                  Groover::INPUT_TUPLET_ROTATION_CV);
        addKnob<comp::SingleKnob>(smallX(1), rotation, Groover::PARAM_RATCHET_ROTATION, "rat.",
                                  Groover::INPUT_RATCHET_ROTATION_CV);
        addKnob<comp::SingleKnob>(smallX(2), rotation, Groover::PARAM_DENSITY_ROTATION, "dens.",
                                  Groover::INPUT_DENSITY_ROTATION_CV);
        addKnob<comp::SingleKnob>(smallX(3), rotation, Groover::PARAM_VELOCITY_ROTATION, "vel.",
                                  Groover::INPUT_VELOCITY_ROTATION_CV);

        constexpr float kStageWidth = 44.0F;
        const float stageX = smallX(5) + kPortRadius + 10.0F;
        addGroup("RANDOM", kHints.random, smallX(3) + kPortRadius + kHeaderSpace, kRotationY,
                 stageX + kStageWidth);
        addKnob<comp::SingleKnob>(smallX(4), rotation, Groover::PARAM_SKIP, "skip",
                                  Groover::INPUT_SKIP_CV);
        content_->addChild(new GrooverDashedDividerWidget((smallX(4) + smallX(5)) * 0.5F,
                                                          rotation - kSmallKnobRadius,
                                                          rotation + kJackGap + kPortRadius));
        addKnob<GrooverRandomRankKnob>(smallX(5), rotation, Groover::PARAM_RANDOM_RANK, "rnd.",
                                       Groover::INPUT_RANDOM_RANK_CV);
        const float stagesTop = rotation - kSmallKnobRadius - 1.0F - kHeaderHeight;
        const float stagePitch = (rotation + kJackGap + kPortRadius - stagesTop) / 5.0F;
        for (const auto& [row, param, title] : {std::tuple{0, Groover::PARAM_RANK_TUPLET, "tuplet"},
                                                {1, Groover::PARAM_RANK_RATCHET, "ratchet"},
                                                {2, Groover::PARAM_RANK_DENSITY, "density"},
                                                {3, Groover::PARAM_RANK_VELOCITY, "velocity"},
                                                {4, Groover::PARAM_RANK_DURATION, "duration"}}) {
            auto* toggle = createParam<GrooverLayerControlWidget<GrooverStageToggle>>(
                Vec(stageX, stagesTop + stagePitch * static_cast<float>(row)), module, param);
            toggle->box.size = Vec(kStageWidth, stagePitch);
            toggle->title = title;
            content_->addChild(toggle);
        }

        constexpr float kIoPitch = 32.0F;
        constexpr float kIoTitleGap = 24.0F;
        const float ioHeader = rotation + kJackGap + kPortRadius + kSectionGap + kHeaderHeight;
        const float ioY = ioHeader + kIoTitleGap;
        const auto inX = [](int i) { return controlX(0) + kIoPitch * static_cast<float>(i); };
        const auto outX = [](int i) { return controlX(6) - kIoPitch * static_cast<float>(4 - i); };
        addGroup("INPUTS", {}, kLeft, ioHeader, inX(1) + kPortRadius);
        addPort<true>(inX(0), ioY, Groover::INPUT_CLOCK, "clock");
        addPort<true>(inX(1), ioY, Groover::INPUT_RESET, "reset");
        addGroup("OUTPUTS", {}, outX(0) - kMargin, ioHeader, lineEnd, true);
        addPort<false>(outX(0), ioY, Groover::OUTPUT_EOC, "eoc");
        addPort<false>(outX(1), ioY, Groover::OUTPUT_EOB, "eob");
        addPort<false>(outX(2), ioY, Groover::OUTPUT_GATE, "gate");
        addPort<false>(outX(3), ioY, Groover::OUTPUT_VELOCITY, "vel.");
        addPort<false>(outX(4), ioY, Groover::OUTPUT_DURATION, "dur.");

        const float staffY = kScoreHeight - 1.0F - 3.0F * groover::kScoreSpace;
        score_ = new groover::GrooverScoreWidget(
            module, Vec(kFlapMargin, ioHeader - kHeaderHeight * 0.35F - staffY),
            Vec(kPatternSize, kScoreHeight), frame_);
        flap_->addChild(score_);

        for (int channel = 0; channel < Groover::kMaxVoices; ++channel) {
            Vec pos(kPickerX + kLcdHeight, kNumbersTop + GrooverLayerPickerWidget::top(channel));
            for (const int first : {Groover::PARAM_SOLO, Groover::PARAM_MUTE}) {
                content_->addChild(
                    createParam<GrooverSoloMuteSwitch>(pos, module, first + channel));
                pos.x += GrooverSoloMuteSwitch::kWidth;
            }
            auto*& gate = gates_.at(static_cast<std::size_t>(channel));
            gate = new groover::GrooverGateLightWidget(
                Vec(kPickerX * 0.5F, kNumbersTop + GrooverLayerPickerWidget::middle(channel)));
            content_->addChild(gate);
        }
        auto* picker = new GrooverLayerPickerWidget(module);
        picker->box.pos = Vec(kPickerX, kNumbersTop);
        content_->addChild(picker);
        content_->addChild(new GrooverHintWidget(
            kHints.picker,
            Vec(kPickerX + (kLcdHeight - kHintSize) * 0.5F, picker->box.getBottom() + kHintGap)));
        auto* name = new GrooverChannelNameFieldWidget;
        name->module = module;
        content_->addChild(name);

        if (preview_) {
            preview_->follow(groover::Preview::input(), 48000.0F);
            score_->follow(true);
            preview_->changed = false;
            for (ParamWidget* param : getParams()) {
                if (auto* knob = dynamic_cast<ThemedKnobBase*>(param)) {
                    const float value = groover::Preview::control(param->paramId);
                    const float angle =
                        rack::math::rescale(value, 0.0F, 1.0F, knob->minAngle, knob->maxAngle);
                    const Vec centre = knob->sw->box.getCenter();
                    knob->tw->identity();
                    knob->tw->translate(centre);
                    knob->tw->rotate(angle);
                    knob->tw->translate(centre.neg());
                    knob->fb->setDirty();
                }
            }
            showSwitchPreview<comp::RoundModeSwitch>();
            showSwitchPreview<comp::RoundTriColorSwitch>();
        }
        layout(module == nullptr || module->pickerOpen, module == nullptr || module->flapOpen);
    }

    void onButton(const ButtonEvent& e) override
    {
        if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT) {
            display_->beginPress();
        }
        ChainModuleWidget::onButton(e);
    }

    void onDoubleClick(const DoubleClickEvent& e) override
    { display_->onDoubleClick(e); }

    void step() override
    {
        if (Groover* groover = getModule<Groover>(); groover != nullptr) {
            groover->followLayerButtons();
            auto shown = groover::displayInput(*groover);
            shown.seconds = static_cast<float>(APP->window->getLastFrameDuration());
            if (frame_.follow(shown, APP->engine->getSampleRate())) { showLayer(shown.channel); }
            display_->follow(shown);
            scoreHint_->off = groover->patternView == Groover::PatternView::Score;
            viewHint_->hint = kHints.views[static_cast<std::size_t>(groover->patternView)];
            placeDisplay(groover);
            const auto open = groover->displayGates();
            for (int channel = 0; channel < Groover::kMaxVoices; ++channel) {
                gates_.at(static_cast<std::size_t>(channel))
                    ->show(open.has(channel), groover->displayGateAt(channel));
            }
            if (groover->pickerOpen != pickerHandle_->open) {
                reconcile(ChainSide::Left, groover->pickerOpen, flapHandle_->open);
            }
            if (groover->flapOpen != flapHandle_->open) {
                reconcile(ChainSide::Right, pickerHandle_->open, groover->flapOpen);
            }
        }
        const bool redraw = frame_.changed || theme_ != currentTheme();
        theme_ = currentTheme();
        if (redraw) { display_->redraw(); }
        score_->follow(redraw);
        scoreHint_->box.pos = score_->box.pos.plus(score_->signatureTop())
                                  .minus(Vec(kHintSize * 0.5F + 3.0F, kHintSize + 4.5F));
        ChainModuleWidget::step();
    }

    void appendContextMenu(Menu* menu) override
    {
        ChainModuleWidget::appendContextMenu(menu);
        auto* groover = dynamic_cast<Groover*>(module);
        if (groover == nullptr) { return; }
        menu->addChild(new MenuSeparator);
        appendPolyphony(menu, groover);
        menu->addChild(new MenuSeparator);
        menu->addChild(createIndexSubmenuItem(
            "Reset mode (Clock)", {"Next clock", "Instant"},
            [groover]() { return static_cast<std::size_t>(groover->resetMode); },
            [groover](std::size_t mode) {
                groover->resetMode = static_cast<Groover::ResetMode>(mode);
            }));
        menu->addChild(createIndexSubmenuItem(
            "Sync update", {"Beat", "Loop"},
            [groover]() { return static_cast<std::size_t>(groover->syncUpdate); },
            [groover](std::size_t index) {
                groover->syncUpdate = static_cast<Groover::SyncUpdate>(index);
            }));
        menu->addChild(createBoolMenuItem(
            "Play sync", "", [groover]() { return groover->playSync; },
            [groover](bool on) { groover->playSync = on; }));
        menu->addChild(new MenuSeparator);
        menu->addChild(createSubmenuItem(
            "Random rank", "", [groover](Menu* rank) { appendRandomRank(rank, groover); }));
    }

   protected:
    void refreshPanel() override
    {
        ChainModuleWidget::refreshPanel();
        layout(pickerHandle_->open, flapHandle_->open);
    }

   private:
    void placeDisplay(const Groover* groover)
    {
        const bool circular =
            groover == nullptr ||
            (groover->patternView == Groover::PatternView::Circular && !groover->multiChannel());
        const float size = circular ? kCircleSize : kPatternSize;
        zoom_->box = Rect(kFlapMargin + (kPatternSize - size) * 0.5F,
                          circular ? kCircleTop : kPatternTop, size, size);
        zoom_->setZoom(size / display_->box.size.x);
    }

    void layout(bool pickerOpen, bool flapOpen)
    {
        content_->box.pos.x = contentX(pickerOpen);
        if (auto* panel = dynamic_cast<rack::app::SvgPanel*>(getPanel())) {
            panel->sw->box.pos.x = contentX(pickerOpen);
        }
        const float width = panelWidth(pickerOpen, flapOpen);
        topology::chain_resize::setWidth(*this, width);
        flap_->setVisible(flapOpen);
        pickerHandle_->open = pickerOpen;
        flapHandle_->open = flapOpen;
        pickerHandle_->box.pos.x = 0.0F;
        flapHandle_->box.pos.x = width - kHandleWidth;
    }

    void reconcile(ChainSide side, bool pickerOpen, bool flapOpen)
    {
        auto* rack = APP->scene != nullptr ? APP->scene->rack : nullptr;
        if (rack == nullptr || rack->getModule(module->id) != this) { return; }
        const topology::chain_resize::Plan plan = topology::chain_resize::snapshotPlan(
            *rack, *this, panelWidth(pickerOpen, flapOpen), side);
        layout(pickerOpen, flapOpen);
        topology::chain_resize::place(*rack, *this, plan);
    }

    template <typename SwitchT>
    void showSwitchPreview()
    {
        for (ParamWidget* param : getParams()) {
            if (auto* control = dynamic_cast<GrooverLayerControlWidget<SwitchT>*>(param)) {
                control->showPreview(static_cast<int>(groover::Preview::control(param->paramId)));
            }
        }
    }

    void showLayer(int layer)
    {
        const std::vector<ParamWidget*> params = getParams();
        if (std::none_of(params.begin(), params.end(), [layer](const ParamWidget* param) {
                return Groover::panelParam(layer, param->paramId) != param->paramId;
            })) {
            return;
        }
        const auto moves = [this, layer](Widget* widget) {
            const auto* param = dynamic_cast<ParamWidget*>(widget);
            return param != nullptr && widget->isDescendantOf(this) &&
                   Groover::panelParam(layer, param->paramId) != param->paramId;
        };
        if (moves(APP->event->getDraggedWidget())) { APP->event->setDraggedWidget(nullptr, 0); }
        if (moves(APP->event->getHoveredWidget())) { APP->event->setHoveredWidget(nullptr); }
        for (ParamWidget* param : params) {
            param->paramId = Groover::panelParam(layer, param->paramId);
        }
    }

    std::unique_ptr<groover::DisplayFrame> preview_;
    groover::DisplayFrame& frame_;
    groover::GrooverPatternWidget* display_ = nullptr;
    groover::GrooverScoreWidget* score_ = nullptr;
    GrooverHintWidget* scoreHint_ = nullptr;
    GrooverHintWidget* viewHint_ = nullptr;
    rack::widget::ZoomWidget* zoom_ = nullptr;
    std::array<groover::GrooverGateLightWidget*, Groover::kMaxVoices> gates_{};
    rack::widget::Widget* content_ = nullptr;
    rack::widget::Widget* flap_ = nullptr;
    GrooverFlapHandleWidget* pickerHandle_ = nullptr;
    GrooverFlapHandleWidget* flapHandle_ = nullptr;
    ThemeId theme_ = currentTheme();

    void addGroup(std::string_view text,
                  std::string_view hint,
                  float x,
                  float baselineY,
                  float right = 0.0F,
                  bool trailing = false)
    { content_->addChild(new GrooverGroupHeaderWidget(text, hint, x, baselineY, right, trailing)); }

    template <typename ControlT>
    void setCvSource(ControlT* control, int cvInput)
    {
        if (auto* groover = static_cast<const Groover*>(module)) {
            control->cvSource = [groover, cvInput](int paramId, float value) {
                return groover->knobCv(paramId, cvInput, value);
            };
        }
    }

    template <typename KnobT = comp::Knob>
    void addKnob(float x, float y, int param, std::string_view title, int cvInput = kNoCv)
    {
        auto* knob =
            createParamCentered<GrooverLayerControlWidget<KnobT>>(Vec(x, y), module, param);
        knob->setTitle(title);
        if (cvInput != kNoCv) { setCvSource(knob, cvInput); }
        content_->addChild(knob);
        if (cvInput != kNoCv) { addPort<true>(x, y + kJackGap, cvInput, {}); }
    }

    void addCell(float x, float y, int param, int subxInput)
    {
        auto* lcd = createParamCentered<GrooverCountCellWidget>(Vec(x, y), module, param);
        lcd->box = comp::lcdBox(Vec(x, y), kCellSize);
        setCvSource(lcd, GrooverObservation::subxCv(subxInput));
        content_->addChild(lcd);
    }

    template <bool IsInput>
    void addPort(float x, float y, int id, std::string_view title)
    {
        auto* port = IsInput ? createInputCentered<comp::Port>(Vec(x, y), module, id)
                             : createOutputCentered<comp::Port>(Vec(x, y), module, id);
        port->setTitle(title);
        content_->addChild(port);
    }
};

}  // namespace

Model* modelGroover = createModel<Groover, GrooverWidget>("Groover");
