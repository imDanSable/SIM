#include "Spike.hpp"

[[gnu::always_inline]] inline void Spike::route(const ProcessArgs& args, Notices notices)
{
    if (notices) { notices = adoptNotices(notices); }
    const bool nudged = observation_.readReXTriggers();
    switch (mode_) {
        case Mode::ClockTrack: clockTrack(args, notices, nudged); break;
        case Mode::PhasorSample: phasorSample(args, notices); break;
        case Mode::PhasorTrack: phasorTrack(args, notices, nudged); break;
        default: clockSample(args, notices); break;
    }
}

template class Main<Spike>;
