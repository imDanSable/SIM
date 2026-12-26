#pragma once

#include "../../plugin.hpp"
#include "GrooverPorts.hpp"

namespace groover {

inline const float kRowPadding = rack::mm2px(0.8F);
constexpr float kRowHeight = 10.0F;
constexpr float kRowPitch = 12.0F;
constexpr float kRowGroupGap = 4.0F;

inline float rowTop(int channel)
{
    return kRowPadding + kRowPitch * static_cast<float>(channel) +
           kRowGroupGap * static_cast<float>(channel / 4);
}

inline float rowMiddle(int channel)
{ return rowTop(channel) + kRowHeight * 0.5F; }

inline float rowEnd(int channel)
{
    return channel == GrooverPorts::kMaxVoices - 1
               ? rowTop(channel) + kRowHeight + kRowPadding
               : (rowMiddle(channel) + rowMiddle(channel + 1)) * 0.5F;
}

}  // namespace groover
