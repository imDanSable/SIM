#pragma once

#include "../expanders/inx/InX.hpp"
#include "../expanders/modx/ModX.hpp"
#include "../expanders/rex/ReX.hpp"
#include "../topology/Composition.hpp"
#include "../topology/Connectable.hpp"

#include <array>
#include <cstdint>
#include <optional>

class EndpointObservation;
class PhiObservation;
class SequenceObservation;
class SpikeObservation;

class LeftBinding {
   public:
    LeftBinding() = default;

   private:
    struct Chain {
        std::array<topology::OperationSpec, topology::kMaxOperations> operations{};
        int operationCount = 0;
        std::array<std::uint64_t, topology::kMaxOperations> identities{};
        std::array<ReX*, topology::kMaxReX> rex{};
        InX* inx = nullptr;
        ModX* modx = nullptr;
    };

    [[nodiscard]] static Chain project(Connectable& main)
    {
        Chain chain;
        const auto members = main.chainMembers(ChainSide::Left);
        int op = 0;
        int rexSlot = 0;
        for (int index = static_cast<int>(members.size()) - 1; index >= 0; --index) {
            auto* module = members[static_cast<std::size_t>(index)];
            if (auto* rex = dynamic_cast<ReX*>(module)) {
                if (op >= topology::kMaxOperations || rexSlot >= topology::kMaxReX) { break; }
                chain.rex[static_cast<std::size_t>(rexSlot)] = rex;
                chain.identities[static_cast<std::size_t>(op)] = rex->bindingIdentity;
                chain.operations[static_cast<std::size_t>(op)] = {
                    topology::OperationKind::ReX, static_cast<std::uint8_t>(rexSlot)};
                ++rexSlot;
                ++op;
            }
            else if (auto* inx = dynamic_cast<InX*>(module)) {
                if (op >= topology::kMaxOperations) { break; }
                chain.inx = inx;
                chain.identities[static_cast<std::size_t>(op)] = inx->bindingIdentity;
                chain.operations[static_cast<std::size_t>(op)] = {topology::OperationKind::InX, 0};
                ++op;
            }
            else if (auto* modx = dynamic_cast<ModX*>(module)) {
                chain.modx = modx;
            }
        }
        chain.operationCount = op;
        return chain;
    }

    bool refresh(Module& main)
    {
        auto& elected = static_cast<Connectable&>(main);
        const auto publication = elected.publicationId();
        if (publication == observedPublication_) { return false; }
        observedPublication_ = publication;
        if (!elected.isMainModule()) {
            ready_ = false;
            members_ = {};
            return false;
        }

        const auto next = project(elected);
        const bool changed = next.operationCount != members_.operationCount ||
                             next.identities != members_.identities;
        members_ = next;
        ready_ = true;
        return changed;
    }

    void invalidate()
    {
        observedPublication_ = 0;
        ready_ = false;
        members_ = {};
    }

    [[nodiscard]] const Chain* members() const
    { return ready_ ? &members_ : nullptr; }

    Chain members_{};
    std::uint64_t observedPublication_ = 0;
    bool ready_ = false;

    friend class EndpointObservation;
    friend class PhiObservation;
    friend class SequenceObservation;
    friend class SpikeObservation;
};
