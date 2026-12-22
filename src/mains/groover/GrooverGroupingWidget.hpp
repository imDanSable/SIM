#pragma once

#include "GrooverFrame.hpp"
#include "GrooverPanel.hpp"

namespace groover {

struct GrooverGroupingWidget : rack::widget::OpaqueWidget {
    GrooverGroupingWidget(Groover* owner, const DisplayFrame& frame, Rect area);

    void draw(const DrawArgs& args) override;
    void onButton(const ButtonEvent& e) override;
    void onEnter(const EnterEvent& e) override;
    void onLeave(const LeaveEvent& e) override;
    void onHide(const HideEvent& e) override;

   private:
    [[nodiscard]] const Grouping& entered() const;

    Groover* module_ = nullptr;
    const DisplayFrame& frame_;
    HoverTip tip_;
};

}  // namespace groover
