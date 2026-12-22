#pragma once

#include "GrooverDisplay.hpp"
#include "GrooverFrame.hpp"

namespace groover {

void appendNotation(Menu* menu, Groover* groover, const DisplayFrame& frame);

struct GrooverScoreWidget : rack::widget::Widget {
    GrooverScoreWidget(Groover* owner,
                       Vec pos,
                       Vec size,
                       const DisplayFrame& frame,
                       bool part = false);
    void follow(bool redraw);
    void redraw();
    [[nodiscard]] Vec signatureTop() const;

    void draw(const DrawArgs& args) override;
    void drawLayer(const DrawArgs& args, int layer) override;
    void onButton(const ButtonEvent& e) override;

   private:
    using Built = DisplayFrame::Built;
    using Feature = Groover::DisplayFeature;
    struct Ink;

    Groover* module_ = nullptr;
    bool part_ = false;
    PageCaches caches_{};
    ScorePages pages_;
    ScoreFit fit_;
    PageTurn turn_;
    const DisplayFrame& frame_;
    Groover::SkipMask struck_{};

    [[nodiscard]] bool shows(Feature feature) const;
    [[nodiscard]] int musicFont(NVGcontext* vg) const;
    void drawInk(NVGcontext* vg, int cacheIndex) const;
    void drawPage(NVGcontext* vg, const ScorePage& page) const;
};

}  // namespace groover
