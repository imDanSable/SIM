#include "Groover.hpp"

#include "../../helpers/ResetOrder.hpp"

[[gnu::always_inline]] inline void Groover::route(const ProcessArgs& args, Notices notices)
{
    if (notices.structural()) { adoptStructure(); }
    const bool resetEdge = observation_.resetEdge();
    const bool inhibited = observation_.resetInhibited(args.sampleTime);
    if (resetEdge) { forgetEdges(); }
    if (!observation_.clockConnected()) {
        if (resetEdge) { pendingResets_ = helper::VoiceMask::first(voiceCount_); }
        return;
    }
    if (observation_.widthMoved()) { noteStructureChange(); }
    ++now_;
    auto edges = observation_.observeClock(voiceCount_);
    if (inhibited) { edges = {}; }
    const auto order =
        helper::orderReset(resetEdge, resetEdge && resetMode == ResetMode::Instant,
                           helper::VoiceMask::first(voiceCount_), edges, pendingResets_);
    if (edges.any()) { measurePeriods(edges); }
    const auto beatEntries = edges.without(order.queued) | order.restarts;
    if (beatEntries.any()) { enterBeats(beatEntries, order.restarts); }
    if (pending_.any()) { composeQueued(); }
    if (now_ >= due_) { playDue(); }
}

template class Main<Groover>;
