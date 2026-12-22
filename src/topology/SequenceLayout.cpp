#include "SequenceLayout.hpp"

void SequenceLayout::compose(std::span<const topology::OperationSpec> operations,
                             const topology::LayoutFacts& read) noexcept
{
    facts = read;
    steps = topology::stepChain(16, 16, operations, facts.rex, facts.inX.inserted());
    valid_ = true;
    inXPorts = 0;
    std::uint16_t baseSteps = 0;
    for (int position = 0; position < steps.length; ++position) {
        const auto recipe = topology::recipe(steps.route(position, facts.inX), facts.inX);
        recipes[static_cast<std::size_t>(position)] = recipe;
        if (recipe.baseStep >= 0) {
            baseSteps |= static_cast<std::uint16_t>(1U << static_cast<unsigned>(recipe.baseStep));
        }
        const auto& source = recipe.combine ? recipe.secondary : recipe.primary;
        if (source.kind == topology::SourceKind::Port) {
            inXPorts |= static_cast<std::uint16_t>(1U << static_cast<unsigned>(source.index));
        }
    }
    played = baseSteps;
}
