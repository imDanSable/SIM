#pragma once

#include "../expanders/outx/OutX.hpp"
#include "../topology/SequenceLayout.hpp"
#include "EndpointObservation.hpp"

#include <array>
#include <cstdint>
#include <span>

class SequenceObservation {
   public:
    SequenceObservation(Connectable& main, int mainOutput) noexcept;

    void onPortChange(const Module::PortChangeEvent& event) noexcept;
    [[nodiscard]] bool demanded() const noexcept
    { return mainConnected_ || outMask_ != 0; }

    [[nodiscard]] std::span<const topology::OperationSpec> acquireMembers(
        bool due,
        topology::LayoutFacts& facts) noexcept;
    [[nodiscard]] bool live() const noexcept
    { return live_; }

    [[nodiscard]] bool holds(std::span<const float, 16> sequence, int length) noexcept;
    void publish(std::span<const float, 16> sequence, int length) noexcept;

    void bindChain(SequenceLayout& layout) noexcept
    {
        bindRight();
        bindLeft();
        layout.invalidate();
    }
    void adoptStructure() noexcept
    {
        bindRight();
        invalidatePublication();
        const auto* bound = left_.members();
        reXTriggerPatched_ = bound != nullptr && EndpointObservation::reXTriggerPatched(*bound);
    }
    bool readReXTriggers() noexcept
    { return reXTriggerPatched_ && EndpointObservation::readReXTriggers(*left_.members()); }
    [[nodiscard]] bool sampleDue(bool due) noexcept
    {
        const bool counted = readReXTriggers();
        return due || following_ || counted;
    }

    void bindRight() noexcept;
    void bindLeft() noexcept
    { left_.refresh(main_); }
    void invalidatePublication() noexcept
    {
        publishedMain_ = -1;
        publishedOut_.fill(-1);
        heldLength_ = -1;
    }

   protected:
    [[nodiscard]] const LeftBinding::Chain* members() const noexcept
    { return left_.members(); }

    Connectable& main_;

   private:
    struct OutModes {
        bool normalled = false;
        bool cut = false;
        bool operator==(const OutModes&) const = default;
    };
    static void publish(Output& output,
                        std::int8_t& published,
                        std::span<const float> values) noexcept;

    int mainOutput_;
    bool mainConnected_ = false;
    LeftBinding left_;
    OutX* out_ = nullptr;
    std::uint16_t outMask_ = 0;
    OutModes modes_{};
    std::int8_t publishedMain_ = -1;
    std::array<std::int8_t, 16> publishedOut_{};
    std::array<float, 16> held_{};
    int heldLength_ = -1;
    bool live_ = false;
    bool following_ = false;
    bool reXTriggerPatched_ = false;
};
