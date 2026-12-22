#include "Bank.hpp"

void Bank::follow(bool due) noexcept
{
    if (observation_.sampleDue(due)) { update(due); }
}

void Bank::update(bool due) noexcept
{
    std::uint16_t gates = 0;
    const int length = evaluateSequence(due, gates);
    if (observation_.demanded()) { publish(gates, length); }
}

int Bank::evaluateSequence(bool due, std::uint16_t& gates) noexcept
{
    const bool latchesMoved = due && readControls();
    const bool was = observation_.live();
    topology::LayoutFacts facts = layout_.facts;
    const auto operations = observation_.acquireMembers(due, facts);
    const bool composed = layout_.adopt(operations, facts);
    if (composed || latchesMoved) { observation_.publishLights(controls_.latches, layout_.played); }
    if (observation_.live() && !was) { observation_.forgetInXGates(); }
    if (!observation_.demanded()) { return 0; }

    observation_.acquireInXGates(layout_.inXPorts, layout_.facts.inX);
    for (int position = 0; position < layout_.steps.length; ++position) {
        const auto& recipe = layout_.recipes[static_cast<std::size_t>(position)];
        bool gate = recipe.baseStep >= 0 && ((controls_.latches >> recipe.baseStep) & 1U) != 0;
        const auto& source = recipe.combine ? recipe.secondary : recipe.primary;
        if (source.kind == topology::SourceKind::Port) {
            const bool high =
                observation_.inXGate(source.index, source.channel < 0 ? 0 : source.channel);
            gate = recipe.combine ? gate && high : high;
        }
        if (gate) { gates |= static_cast<std::uint16_t>(1U << static_cast<unsigned>(position)); }
    }
    return layout_.steps.length;
}
