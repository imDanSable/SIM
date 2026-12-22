#pragma once

#include "../../comp/WidgetConstants.hpp"

namespace groover_panel {

inline constexpr float kPickerWidth = 3.0F * sim_widget::kHp;
inline constexpr float kMainWidth = 16.0F * sim_widget::kHp;
inline constexpr float kFlapWidth = 20.0F * sim_widget::kHp;

[[nodiscard]] constexpr float panelWidth(bool pickerOpen, bool flapOpen) noexcept
{ return kMainWidth + (pickerOpen ? kPickerWidth : 0.0F) + (flapOpen ? kFlapWidth : 0.0F); }

[[nodiscard]] constexpr float contentX(bool pickerOpen) noexcept
{ return pickerOpen ? 0.0F : -kPickerWidth; }

}  // namespace groover_panel
