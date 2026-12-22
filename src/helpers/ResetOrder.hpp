#pragma once

#include "VoiceMask.hpp"

namespace helper {

struct ResetOrder {
    VoiceMask restarts;
    VoiceMask accepted;
    VoiceMask queued;
    VoiceMask waiting;
};

[[nodiscard]] constexpr ResetOrder orderReset(bool resetEdge,
                                              bool instant,
                                              VoiceMask live,
                                              VoiceMask driverEdges,
                                              VoiceMask& pending) noexcept
{
    ResetOrder order;
    if (resetEdge) {
        pending = instant ? VoiceMask{} : live;
        order.restarts = instant ? live : VoiceMask{};
    }
    if (pending.any()) {
        pending &= live;
        order.queued = pending;
        order.accepted = pending & driverEdges;
        pending = pending.without(order.accepted);
        order.restarts |= order.accepted;
    }
    order.waiting = pending;
    return order;
}

}  // namespace helper
