#include "Via.hpp"

#include <array>

void Via::publishSequence(bool readControls) noexcept
{
    topology::LayoutFacts observed = facts_;
    const auto operations = observation_.acquire(readControls, observed);
    if (!layoutValid_ || observed != facts_) {
        facts_ = observed;
        layout_ = topology::stepChain(facts_.baseLength, kPolyDomain, operations, facts_.rex,
                                      facts_.inX.inserted());
        layoutValid_ = true;
    }

    topology::RuntimeValues values;
    std::array<float, 16> sequence{};
    for (int position = 0; position < layout_.length; ++position) {
        const auto recipe = topology::recipe(layout_.route(position, facts_.inX), facts_.inX);
        observation_.acquireSources(values, recipe, facts_);
        const auto resolved = topology::evaluateVoltage(recipe, 0, values);
        sequence[static_cast<std::size_t>(position)] = resolved.value;
    }
    observation_.publish(sequence, layout_.length);
}
