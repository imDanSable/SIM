#include "GrooverGroupingMenuWidget.hpp"

#include "../../theme/Palette.hpp"
#include "GrooverFrame.hpp"
#include "GrooverGrouping.hpp"
#include "GrooverLayerCommands.hpp"
#include "GrooverScore.hpp"

namespace groover {
namespace {

constexpr float kMenuWidth = 360.0F;
constexpr float kRow = BND_WIDGET_HEIGHT;
constexpr float kBarInset = 6.0F;
constexpr float kNumberWidth = 11.0F;

Groover* menuModule(rack::app::ModuleWidget* owner)
{ return owner ? owner->getModule<Groover>() : nullptr; }

struct GroupingField : rack::ui::TextField {
    rack::WeakPtr<rack::app::ModuleWidget> owner;
    rack::ui::MenuLabel* heading = nullptr;
    int layer = 0;
    int beats = 0;
    int pulses = 0;
    GroupingDraft draft;

    float pulseWidth() const
    { return (kMenuWidth - 2.0F * kBarInset) / static_cast<float>(pulses); }

    void refresh(Groover& groover)
    {
        const auto& meter = groover.frame().drawn().params;
        beats = meter.beats;
        pulses = groover.frame().barPulses();
        placeholder = barlowGrouping(beats, meter.rate);
        draft = draftGrouping(text, groover.grouping(layer).text, pulses, placeholder);
        heading->text = "Grouping: " + groover.channelHeading(layer) + " · " +
                        std::to_string(pulses) + (pulses == 1 ? " pulse" : " pulses");
        if (draft.remaining > 0 &&
            pulseWidth() * static_cast<float>(draft.remaining) < kNumberWidth) {
            heading->text += " · " + std::to_string(draft.remaining) + " left";
        }
        if (draft.preview) { groover.previewGrouping(layer, *draft.preview); }
    }

    void step() override
    {
        auto* groover = menuModule(owner.get());
        if (!groover || groover->frame().channel != layer || !groover->frame().groupingEditable()) {
            getAncestorOfType<rack::ui::MenuOverlay>()->requestDelete();
            return;
        }
        if (beats != groover->frame().drawn().params.beats ||
            pulses != groover->frame().barPulses()) {
            refresh(*groover);
        }
        TextField::step();
    }

    void onChange(const ChangeEvent& e) override
    {
        if (auto* groover = menuModule(owner.get())) { refresh(*groover); }
        TextField::onChange(e);
    }

    void onRemove(const RemoveEvent& e) override
    {
        if (auto* groover = menuModule(owner.get())) { groover->cancelGroupingPreview(); }
        TextField::onRemove(e);
    }

    void save(std::string_view value)
    {
        auto* groover = menuModule(owner.get());
        if (groover && applyGrouping(groover, layer, value)) {
            getAncestorOfType<rack::ui::MenuOverlay>()->requestDelete();
        }
    }

    void onAction(const ActionEvent&) override
    { save(draft.submission(text)); }

    void onSelectKey(const SelectKeyEvent& e) override
    {
        if (!draft.picks.empty() && (e.action == GLFW_PRESS || e.action == GLFW_REPEAT)) {
            if (e.isKeyCommand(GLFW_KEY_UP) || e.isKeyCommand(GLFW_KEY_DOWN)) {
                draft.moveHighlight(e.isKeyCommand(GLFW_KEY_UP));
            }
            else if (e.isKeyCommand(GLFW_KEY_TAB)) {
                if (e.action == GLFW_PRESS && draft.highlighted() < draft.picks.size()) {
                    setText(draft.picks[draft.highlighted()].text);
                }
            }
            else {
                return TextField::onSelectKey(e);
            }
            e.consume(this);
            return;
        }
        TextField::onSelectKey(e);
    }

    void onButton(const ButtonEvent& e) override
    {
        if (!text.empty() && e.button == GLFW_MOUSE_BUTTON_LEFT && e.pos.x >= box.size.x - kRow) {
            if (e.action == GLFW_PRESS) { setText(""); }
            e.consume(this);
            return;
        }
        TextField::onButton(e);
    }

    void draw(const DrawArgs& args) override
    {
        TextField::draw(args);
        if (text.empty()) { return; }
        auto* vg = args.vg;
        nvgSave(vg);
        nvgIntersectScissor(vg, 0, 0, box.size.x, box.size.y);
        nvgFontFaceId(vg, APP->window->uiFont->handle);
        nvgFontSize(vg, BND_LABEL_FONT_SIZE);
        auto ink = bndGetTheme()->textFieldTheme.textColor;
        ink.a *= 0.55F;
        nvgFillColor(vg, ink);
        constexpr float kBaseline = BND_WIDGET_HEIGHT - BND_TEXT_PAD_DOWN;
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
        nvgText(vg, box.size.x - 0.5F * kRow, kBaseline, "×", nullptr);

        const auto suffix = draft.completion(draft.highlighted());
        if (!suffix.empty() && selection == cursor && cursor == static_cast<int>(text.size())) {
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
            const float x =
                BND_TEXT_RADIUS + nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, nullptr);
            nvgText(vg, x, kBaseline, suffix.data(), suffix.data() + suffix.size());
        }
        nvgRestore(vg);
    }
};

struct GroupingChoices : rack::widget::OpaqueWidget {
    explicit GroupingChoices(GroupingField& field) : field_(field) {}

    void step() override
    {
        float height = field_.draft.firstPick(kRow) + kRow;
        for (const auto& pick : field_.draft.picks) {
            height += pick.height(kRow, separator_.box.size.y);
        }
        box.size = Vec(kMenuWidth, height);
    }

    void onHover(const HoverEvent& e) override
    {
        hovered_ = pickAt(e.pos.y);
        OpaqueWidget::onHover(e);
    }

    void onLeave(const LeaveEvent& e) override
    {
        hovered_.reset();
        OpaqueWidget::onLeave(e);
    }

    void onSelect(const SelectEvent& e) override
    { e.consume(&field_); }

    void onButton(const ButtonEvent& e) override
    {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
            const auto row = pickAt(e.pos.y);
            if (e.action == GLFW_PRESS) {
                pressed_ = row ? std::optional(field_.draft.picks[*row].text) : std::nullopt;
            }
            else if (row && APP->event->getDraggedWidget() == this &&
                     field_.draft.picks[*row].text == pressed_) {
                field_.save(*pressed_);
            }
        }
        e.consume(this);
    }

    void draw(const DrawArgs& args) override
    {
        auto* vg = args.vg;
        const auto& draft = field_.draft;
        nvgSave(vg);
        nvgIntersectScissor(vg, 0, 0, box.size.x, box.size.y);
        if (draft.hasBar()) { drawBar(vg); }
        float y = draft.firstPick(kRow);
        if (!draft.hint.empty()) { label(vg, y - kRow, draft.hint); }
        for (std::size_t i = 0; i < draft.picks.size(); ++i) {
            const auto& pick = draft.picks[i];
            if (hovered_ == i && i != draft.highlighted()) {
                nvgBeginPath(vg);
                nvgRect(vg, 0.0F, y, box.size.x, kRow);
                nvgFillColor(vg, rack::color::alpha(bndGetTheme()->menuTheme.textColor, 0.14F));
                nvgFill(vg);
            }
            bndMenuItem(vg, 0, y, box.size.x, kRow,
                        i == draft.highlighted() ? BND_ACTIVE : BND_DEFAULT, -1,
                        pick.text.empty() ? "Barlow" : pick.text.c_str());
            y += kRow;
            for (const auto& origin : pick.origins) {
                label(vg, y, origin);
                y += kRow;
            }
            if (!pick.origins.empty()) {
                separator_.box.pos.y = y;
                separator_.box.size.x = box.size.x;
                drawChild(&separator_, args);
                y += separator_.box.size.y;
            }
        }
        label(vg, y, draft.keyHint());
        nvgRestore(vg);
    }

   private:
    GroupingField& field_;
    std::optional<std::size_t> hovered_;
    std::optional<std::string> pressed_;
    rack::ui::MenuSeparator separator_;

    std::optional<std::size_t> pickAt(float at) const
    { return field_.draft.pickAt(at - field_.draft.firstPick(kRow), kRow, separator_.box.size.y); }

    void label(NVGcontext* vg, float y, const std::string& text) const
    { bndMenuLabel(vg, 0, y, box.size.x, kRow, -1, text.c_str()); }

    void drawBar(NVGcontext* vg) const
    {
        const float step = field_.pulseWidth();
        nvgFontFaceId(vg, APP->window->uiFont->handle);
        nvgFontSize(vg, 12.0F);
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        float x = kBarInset;
        auto segment = [&](int n, bool remaining) {
            const float width = step * static_cast<float>(n);
            nvgBeginPath(vg);
            nvgRoundedRect(vg, x, 3.0F, width - 2.0F, kRow - 5.0F, 2.0F);
            nvgFillColor(vg, remaining ? palette::rgb(palette::Color::tabGray)
                                       : palette::rgb(palette::Color::amber));
            nvgFill(vg);
            for (int i = 1; i < n; ++i) {
                nvgBeginPath(vg);
                nvgRect(vg, x + static_cast<float>(i) * step - 1.0F, 3, 1, kRow - 5);
                nvgFillColor(vg, nvgRGBA(0, 0, 0, 40));
                nvgFill(vg);
            }
            if (width >= kNumberWidth) {
                std::string number = std::to_string(n);
                if (remaining && width > 50.0F) { number += " left"; }
                nvgFillColor(vg, remaining ? palette::rgb(palette::Color::white)
                                           : palette::rgb(palette::Color::charcoal));
                nvgText(vg, x + width * 0.5F - 1.0F, kRow * 0.5F, number.c_str(), nullptr);
            }
            x += width;
        };
        for (const int n : field_.draft.groups) {
            segment(n, false);
        }
        if (field_.draft.remaining > 0) { segment(field_.draft.remaining, true); }
    }
};

}  // namespace

rack::ui::TextField* openGroupingMenu(rack::app::ModuleWidget* owner, int layer)
{
    auto* groover = menuModule(owner);
    if (!groover) { return nullptr; }
    auto* menu = createMenu();
    auto* field = new GroupingField;
    field->heading = createMenuLabel("");
    menu->addChild(field->heading);
    field->owner = owner;
    field->layer = layer;
    field->box.size = Vec(kMenuWidth, kRow);
    field->text = groover->grouping(layer).text;
    field->selectAll();
    field->refresh(*groover);
    menu->addChild(field);
    menu->addChild(new GroupingChoices(*field));
    APP->event->setSelectedWidget(field);
    return field;
}

}  // namespace groover
