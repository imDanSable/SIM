#pragma once

namespace sim_widget {

inline constexpr float kHp = 15.0F;

inline constexpr float kJackyStart = 88.58267718F;
inline constexpr float kJackySpace = 22.145669295F;
inline constexpr float kJackyNtxt = 33.956692919F;
inline constexpr float kParamJackNtxt = 60.0F;

inline constexpr float kIoFirstY = 108.110236220F;
inline constexpr float kIoLastY = 211.692913386F;
inline constexpr float kIoMiddleY = (kIoFirstY + kIoLastY) / 2.0F;

inline constexpr float kModeSwitchY = 45.0F;
inline constexpr float kDisplayY = 52.0F;
inline constexpr float kLowRow = 277.559055164F;
inline constexpr float kOutputBadgeY = kLowRow + kJackySpace + 24.0F;
inline constexpr float kRatioLcdGap = 37.795275591F;

}  // namespace sim_widget
