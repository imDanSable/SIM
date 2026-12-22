#include "GrooverGroupingWidget.hpp"

#include "GrooverDisplay.hpp"
#include "GrooverGroupingMenuWidget.hpp"
#include "GrooverScore.hpp"
#include "Tooltips.hpp"

#include <string>

#include "../../comp/Switch.hpp"

namespace groover {
namespace {

constexpr float kInactiveAlpha = 0.4F;
constexpr float kBlockRadius = 1.5F;

}  // namespace

GrooverGroupingWidget::GrooverGroupingWidget(Groover* owner, const DisplayFrame& frame, Rect area)
    : module_(owner), frame_(frame)
{ box = area; }

const Grouping& GrooverGroupingWidget::entered() const
{
    static const Grouping empty;
    return module_ != nullptr ? module_->groupingWithPreview(frame_.channel) : empty;
}

void GrooverGroupingWidget::draw(const DrawArgs& args)
{
    if (!frame_.shown) { return; }
    NVGcontext* vg = args.vg;
    const DisplayFrame::Built& drawn = frame_.drawn();
    const GroupLayout layout = groupBlocks(drawn.tree, drawn.params, entered());
    const GroupRows rows(box.size.y, layout.rows);
    const NVGcolor ink = themed(palette::panelText);
    nvgSave(vg);
    const float fontSize = rack::mm2px(comp::kSwitchLabelSizeMm);
    bool showCounts = false;
    if (const auto font = comp::fontOrbitron()) {
        nvgFontFaceId(vg, font->handle);
        nvgFontSize(vg, fontSize);
        nvgTextLetterSpacing(vg, 0.0F);
        nvgFillColor(vg, ink);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BOTTOM);
        const auto title = "Pulses: " + std::to_string(frame_.barPulses());
        nvgText(vg, 0.0F, -1.0F, title.c_str(), nullptr);

        showCounts = rows.fitsHeight(fontSize);
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
    }

    const int beats = drawn.params.beats;
    const GroupLoop loop(frame_.nextLoop, beats);
    const float beatWidth = box.size.x / static_cast<float>(beats);
    const float start = static_cast<float>(loop.start) * beatWidth;
    const float end = static_cast<float>(loop.end) * beatWidth;
    nvgStrokeWidth(vg, GroupRows::kStroke);
    nvgBeginPath(vg);
    for (float x : {start, end}) {
        nvgMoveTo(vg, x, 0.0F);
        nvgLineTo(vg, x, box.size.y);
    }
    nvgStrokeColor(vg, themed(kScoreInk, 0.75F));
    nvgStroke(vg);

    if (layout.inactive) { nvgGlobalAlpha(vg, kInactiveAlpha); }
    nvgBeginPath(vg);
    const float countY = (rows.height + GroupRows::digitHeight(fontSize)) * 0.5F;
    int lastCount = 0;
    std::string label;
    float labelWidth = 0.0F;
    for (const GroupBlock& block : layout.blocks) {
        const float x = static_cast<float>(block.from) * box.size.x;
        const float y = static_cast<float>(block.level) * (rows.height + rows.gap);
        const float width = static_cast<float>(block.to - block.from) * box.size.x;
        const float inset = GroupRows::inset(width);
        nvgRoundedRect(vg, x + 0.5F * inset, y, width - inset, rows.height, kBlockRadius);
        if (!showCounts) { continue; }

        const int count = layout.pulsesIn(block);
        if (count != lastCount) {
            lastCount = count;
            label = std::to_string(count);
            float bounds[4];
            nvgTextBounds(vg, 0.0F, 0.0F, label.c_str(), nullptr, bounds);
            labelWidth = 2.0F * std::max(-bounds[0], bounds[2]);
        }
        if (GroupRows::fitsWidth(width, labelWidth)) {
            nvgText(vg, x + width * 0.5F, y + countY, label.c_str(), nullptr);
        }
    }
    nvgStrokePaint(
        vg, nvgBoxGradient(vg, std::min(start, end), -2.0F, std::abs(end - start),
                           box.size.y + 4.0F, 0.0F, 1.0F, nvgTransRGBAf(ink, loop.betweenAlpha),
                           nvgTransRGBAf(ink, loop.outsideAlpha)));
    nvgStroke(vg);
    nvgRestore(vg);
}

void GrooverGroupingWidget::onButton(const ButtonEvent& e)
{
    if (!module_ || !frame_.groupingEditable()) {
        Widget::onButton(e);
        return;
    }
    if (e.action == GLFW_PRESS &&
        (e.button == GLFW_MOUSE_BUTTON_LEFT || e.button == GLFW_MOUSE_BUTTON_RIGHT)) {
        e.consume(openGroupingMenu(getAncestorOfType<rack::app::ModuleWidget>(), frame_.channel));
        return;
    }
    OpaqueWidget::onButton(e);
}

void GrooverGroupingWidget::onEnter(const EnterEvent& e)
{
    if (module_ != nullptr) {
        tip_.show([this] {
            if (!frame_.shown) { return std::string{}; }
            const auto& drawn = frame_.drawn();
            return groupingTip(drawn.tree, drawn.params, entered(), hideHints);
        });
    }
    OpaqueWidget::onEnter(e);
}

void GrooverGroupingWidget::onLeave(const LeaveEvent& e)
{
    tip_.hide();
    OpaqueWidget::onLeave(e);
}

void GrooverGroupingWidget::onHide(const HideEvent& e)
{
    tip_.hide();
    OpaqueWidget::onHide(e);
}

}  // namespace groover
