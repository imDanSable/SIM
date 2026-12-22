#pragma once

#include <vector>

#include "GrooverDisplay.hpp"
#include "GrooverFrame.hpp"

namespace groover {

struct Plane;

void appendLegend(Menu* menu, const Groover* module);

struct GrooverPatternWidget : rack::widget::Widget {
    GrooverPatternWidget(Groover* owner, const DisplayFrame& frame);
    void addSwingControls(Widget* bypass, Widget* bypassAll);
    void redraw();
    void follow(const DisplayFrame::Input& shown);
    void openMenu();

    void step() override;
    void beginPress()
    {
        previousCell_ = pressedCell_;
        pressedCell_ = -1;
    }
    void onButton(const ButtonEvent& e) override;
    void onDoubleClick(const DoubleClickEvent& e) override;
    void draw(const DrawArgs& args) override;
    void drawLayer(const DrawArgs& args, int layer) override;

   private:
    using Built = DisplayFrame::Built;
    using Feature = Groover::DisplayFeature;
    struct Wedges;

    Groover* module_ = nullptr;
    PageCaches caches_{};
    const DisplayFrame& frame_;
    int previousCell_ = -1;
    int pressedCell_ = -1;
    Groover::SkipMask struck_{};
    Groover::PatternView view_ = Groover::PatternView::Circular;
    bool multi_ = false;
    struct LitTree {
        TreeLayout layout;
        TreeGlow glow;
    };
    std::vector<LitTree> trees_;
    Timeline timeline_;
    rack::widget::Widget* parts_ = nullptr;

    [[nodiscard]] Vec centre() const;
    [[nodiscard]] Plane gatePlane() const;
    void placeTree(const Built& built, TreeLayout& out) const;
    [[nodiscard]] std::vector<SlotTurn> drawnSlots(const DisplayFrame& frame) const;
    [[nodiscard]] bool shows(Feature feature) const;
    [[nodiscard]] Rect rowArea() const;
    [[nodiscard]] Rect rowBox(std::size_t i) const;
    [[nodiscard]] Plane rowPlane(std::size_t i) const;
    [[nodiscard]] Rect gridArea() const;
    void drawChannel(NVGcontext* vg, std::size_t channel, Rect band, Vec label, int align) const;
    void drawRows(NVGcontext* vg) const;
    void drawLitRows(NVGcontext* vg) const;
    [[nodiscard]] std::size_t cellCount() const;
    [[nodiscard]] const DisplayFrame& cellFrame(std::size_t i) const;
    template <typename Draw>
    void drawCells(NVGcontext* vg, Draw draw) const;
    float fitCell(NVGcontext* vg, Rect cell) const;
    void drawPatterns(NVGcontext* vg) const;
    void drawPattern(NVGcontext* vg, const DisplayFrame& frame) const;
    void drawLitPattern(NVGcontext* vg, const DisplayFrame& frame, std::size_t i) const;
    void drawPolygon(NVGcontext* vg, const DisplayFrame& frame, Rect cell) const;
    void drawLitPolygon(NVGcontext* vg, const DisplayFrame& frame, Rect cell) const;
    void drawSlots(NVGcontext* vg,
                   const Plane& plane,
                   const DisplayFrame& frame,
                   const std::vector<SlotTurn>& slots) const;
    void drawGrid(NVGcontext* vg, const Params& params) const;
    void drawStructure(NVGcontext* vg, const Built& built) const;
    void drawSwingSlots(NVGcontext* vg, Rect area, const DisplayFrame& frame) const;
    void drawSwing(NVGcontext* vg, const Plane& plane, const DisplayFrame& frame) const;
    void drawLitGates(NVGcontext* vg, const Plane& plane, const DisplayFrame& frame) const;
    void drawTree(NVGcontext* vg, const Built& built) const;
    void drawLitTree(NVGcontext* vg, const Built& built, const LitTree& lit) const;
};

}  // namespace groover
