#include "Arr.hpp"

#include <array>

void Arr::follow(bool due) noexcept
{
    if (observation_.sampleDue(due)) { update(due); }
}

void Arr::update(bool due) noexcept
{
    std::array<float, 16> sequence{};
    const int length = evaluateSequence(due, sequence);
    if (observation_.demanded() && !observation_.holds(sequence, length)) {
        publish(sequence, length);
    }
}

int Arr::evaluateSequence(bool due, std::span<float, 16> sequence) noexcept
{
    if (due) { readControls(); }
    topology::LayoutFacts facts = layout_.facts;
    const auto operations = observation_.acquireMembers(due, facts);
    layout_.adopt(operations, facts);
    if (!observation_.demanded()) { return 0; }

    topology::RuntimeValues values;
    values.base = knobCache_;
    observation_.acquireSources(values, layout_.inXPorts, layout_.facts);
    for (int position = 0; position < layout_.steps.length; ++position) {
        const auto resolved = topology::evaluateVoltage(
            layout_.recipes[static_cast<std::size_t>(position)], 0, values);
        sequence[static_cast<std::size_t>(position)] = resolved.value;
    }
    return layout_.steps.length;
}
