#pragma once

#include <atomic>
#include <cstdint>

#include "../plugin.hpp"
#include "Chain.hpp"

class Notices final {
   public:
    constexpr Notices() noexcept = default;
    [[nodiscard]] static constexpr Notices all() noexcept
    { return Notices{kStructure}; }
    explicit operator bool() const noexcept
    { return word_ != 0; }
    [[nodiscard]] bool structural() const noexcept
    { return (word_ & kStructure) != 0; }

   private:
    friend class Node;
    template <class>
    friend class Main;
    static constexpr unsigned kControl = 1U;
    static constexpr unsigned kStructure = 1U << 31U;
    explicit constexpr Notices(unsigned word) noexcept : word_(word) {}
    unsigned word_ = 0;
};

class Node : public Module {
   public:
    explicit Node(NodeIdentity identity) : identity_(identity) {}

    NodeIdentity identity() const
    { return identity_; }
    Node* mainModule() const
    { return main_; }
    virtual std::int64_t uiMainId() const = 0;

    void noteControlChange() noexcept
    { notices_.fetch_or(Notices::kControl, std::memory_order_release); }
    void noteStructureChange() noexcept
    { notices_.fetch_or(Notices::kStructure, std::memory_order_release); }

    void fromJson(json_t* rootJ) override;
    void onReset(const ResetEvent& event) override;
    void onRandomize(const RandomizeEvent& event) override;
    void onBypass(const BypassEvent&) override
    { noteMainStructure(); }
    void onUnBypass(const UnBypassEvent&) override
    { noteMainStructure(); }

   protected:
    void noteMainStructure() noexcept
    {
        if (main_ != nullptr) { main_->noteStructureChange(); }
    }

    Node* main_ = nullptr;

   private:
    template <class>
    friend class Main;

    void noteOwnControls() noexcept
    {
        if (main_ != nullptr) { main_->noteControlChange(); }
    }

    NodeIdentity identity_;
    std::atomic<unsigned> notices_{Notices::kControl};
};
