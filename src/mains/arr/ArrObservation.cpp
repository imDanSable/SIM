#include "ArrObservation.hpp"

#include <bit>
#include <cmath>

ArrObservation::ArrObservation(Connectable& main,
                               int knobParam,
                               int familyParam,
                               int mainOutput) noexcept
    : SequenceObservation(main, mainOutput), knobParam_(knobParam), familyParam_(familyParam)
{
}

void ArrObservation::acquireKnobs(std::array<float, 16>& knobs) noexcept
{
    for (std::size_t knob = 0; knob < knobs.size(); ++knob) {
        knobs[knob] = main_.params[static_cast<std::size_t>(knobParam_) + knob].getValue();
    }
}

int ArrObservation::acquireFamily() noexcept
{ return static_cast<int>(std::lround(main_.params[familyParam_].getValue())); }

void ArrObservation::acquireSources(topology::RuntimeValues& values,
                                    std::uint16_t ports,
                                    const topology::LayoutFacts& facts) noexcept
{
    const auto* bound = members();
    if (bound == nullptr) { return; }
    for (unsigned rest = ports; rest != 0; rest &= rest - 1U) {
        EndpointObservation::addSource(values, {topology::SourceKind::Port, std::countr_zero(rest)},
                                       main_, 0, *bound, facts);
    }
}
