#include "Composition.hpp"

namespace topology {
namespace {

const float* sourceScalar(const SourceAddress& address,
                          int voice,
                          const RuntimeValues& values) noexcept
{
    if (address.kind == SourceKind::Zero) { return nullptr; }
    std::span<const float> source;
    int channel = address.index;
    if (address.kind == SourceKind::Base) { source = values.base; }
    else {
        source = values.inX[static_cast<std::size_t>(address.index)];
        channel = address.channel;
        if (channel < 0) {
            channel = address.width == 1 ? 0 : voice;
            if (channel < 0 || channel >= address.width) { return nullptr; }
        }
    }
    if (channel < 0 || static_cast<std::size_t>(channel) >= source.size()) { return nullptr; }
    return source.data() + channel;
}

}  // namespace

ValueRecipe recipe(const StepRoute& route, const InXLanes& lanes) noexcept
{
    ValueRecipe result;
    if (route.lane >= 0) {
        result.primary = {SourceKind::Port, route.port, route.lane, 0};
        return result;
    }
    if (route.step < 0) { return result; }
    result.primary = {SourceKind::Base, route.step, 0, 0};
    result.baseStep = static_cast<std::int8_t>(route.step);
    if (route.port >= 0) {
        const SourceAddress port{SourceKind::Port, route.port, -1,
                                 lanes.widths[static_cast<std::size_t>(route.port)]};
        if (route.combine) {
            result.secondary = port;
            result.combine = true;
        }
        else {
            result.primary = port;
        }
    }
    return result;
}

ResolvedValue evaluateVoltage(const ValueRecipe& recipe,
                              int voice,
                              const RuntimeValues& values) noexcept
{
    ResolvedValue result{0.0F, recipe.baseStep};
    const auto read = [&](const SourceAddress& address) {
        const auto* scalar = sourceScalar(address, voice, values);
        if (scalar == nullptr) { return 0.0F; }
        return *scalar;
    };
    result.value = read(recipe.primary);
    if (recipe.combine) { result.value += read(recipe.secondary); }
    return result;
}

}  // namespace topology
