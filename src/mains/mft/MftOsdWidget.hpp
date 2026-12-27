#pragma once

#include "../../plugin.hpp"
#include "MftOsdLayout.hpp"
#include "MftPanel.hpp"

struct MftOsdWidget : widget::Widget {
    explicit MftOsdWidget(Mft& module);
    MftOsdWidget(const MftOsdWidget&) = delete;
    MftOsdWidget& operator=(const MftOsdWidget&) = delete;
    ~MftOsdWidget() override;

    mft::OsdView view;
    bool isHeld() const;
    void step() override;
    void draw(const DrawArgs& args) override;

   private:
    struct HandleWidget;
    struct Fit;

    bool isRow() const
    { return module_.osd.mode == Mft::Osd::Mode::Row; }
    bool isShown() const
    { return view.status || !view.items.empty(); }
    static math::Rect area();
    math::Rect rowArea() const;

    Mft& module_;
    mft::OsdLayout layout_;
    std::unique_ptr<Fit> fit_;
};
