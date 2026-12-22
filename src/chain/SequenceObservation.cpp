#include "SequenceObservation.hpp"

#include "../topology/OutXRoute.hpp"

#include <algorithm>
#include <bit>

SequenceObservation::SequenceObservation(Connectable& main, int mainOutput) noexcept
    : main_(main), mainOutput_(mainOutput)
{ invalidatePublication(); }

void SequenceObservation::onPortChange(const Module::PortChangeEvent& event) noexcept
{ mainConnected_ = event.connecting; }

std::span<const topology::OperationSpec> SequenceObservation::acquireMembers(
    bool due,
    topology::LayoutFacts& facts) noexcept
{
    if (due && outMask_ != 0) {
        const OutModes modes{.normalled = out_->params[OutX::PARAM_NORMALLED].getValue() > 0.5F,
                             .cut = out_->params[OutX::PARAM_CUT].getValue() > 0.5F};
        if (modes != modes_) {
            modes_ = modes;
            invalidatePublication();
        }
    }
    const auto* members = left_.members();
    if (members == nullptr) {
        live_ = false;
        following_ = false;
        return {};
    }

    if (due) {
        facts.inX = {};
        EndpointObservation::inXMode(facts, *members);
        EndpointObservation::inXWidths(facts.inX.widths, *members);
        following_ = demanded() && (facts.inX.widths != decltype(facts.inX.widths){} ||
                                    EndpointObservation::reXCvConnected(*members));
        live_ = following_ || reXTriggerPatched_;
    }

    if (demanded()) { EndpointObservation::rexFacts(facts, *members, 0, due, 16); }
    else if (due) {
        EndpointObservation::rexPanelWindows(facts.rex, *members, 16);
    }
    return std::span(members->operations.data(), static_cast<std::size_t>(members->operationCount));
}

bool SequenceObservation::holds(std::span<const float, 16> sequence, int length) noexcept
{
    if (length == heldLength_ && std::equal(sequence.begin(), sequence.end(), held_.begin())) {
        return true;
    }
    std::copy(sequence.begin(), sequence.end(), held_.begin());
    heldLength_ = length;
    return false;
}

void SequenceObservation::publish(std::span<const float, 16> sequence, int length) noexcept
{
    for (unsigned rest = outMask_; rest != 0; rest &= rest - 1U) {
        const int jack = std::countr_zero(rest);
        const int first = topology::outxFirstPosition(outMask_, jack, modes_.normalled);
        publish(out_->outputs[OutX::OUTPUTS + jack], publishedOut_[static_cast<std::size_t>(jack)],
                sequence.subspan(static_cast<std::size_t>(first),
                                 static_cast<std::size_t>(jack - first + 1)));
    }
    if (!mainConnected_) { return; }

    const unsigned played = (1U << static_cast<unsigned>(length)) - 1U;
    unsigned keep = played;
    if (modes_.cut) {
        const auto inRange = static_cast<std::uint16_t>(outMask_ & played);
        keep &= ~static_cast<unsigned>(topology::outxRoutedPositions(inRange, modes_.normalled));
    }
    std::array<float, 16> kept;
    std::size_t width = 0;
    for (unsigned rest = keep; rest != 0; rest &= rest - 1U) {
        kept[width++] = sequence[static_cast<std::size_t>(std::countr_zero(rest))];
    }
    publish(main_.outputs[mainOutput_], publishedMain_, std::span<const float>(kept.data(), width));
}

void SequenceObservation::publish(Output& output,
                                  std::int8_t& published,
                                  std::span<const float> values) noexcept
{
    const auto width = static_cast<std::int8_t>(values.size());
    if (published != width) {
        output.setChannels(width);
        published = width;
    }
    std::copy(values.begin(), values.end(), output.getVoltages());
}

void SequenceObservation::bindRight() noexcept
{
    OutX* bound = nullptr;
    for (Connectable* member : main_.chainMembers(ChainSide::Right)) {
        if (member->identity() == NodeIdentity::OutX) { bound = static_cast<OutX*>(member); }
    }
    if (out_ != bound) {
        if (out_ != nullptr) {
            for (auto& output : out_->outputs) {
                std::fill_n(output.voltages, PORT_MAX_CHANNELS, 0.0F);
            }
        }
        out_ = bound;
    }
    outMask_ = out_ != nullptr ? out_->connectedOutputMask() : 0;
}
