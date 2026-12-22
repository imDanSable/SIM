#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

#include "../helpers/ControlRate.hpp"
#include "../helpers/Latest.hpp"
#include "Node.hpp"

inline std::atomic<std::uint64_t> nextBindingIdentity{1};

class Satellite;

class Connectable : public Node {
   public:
    const std::uint64_t bindingIdentity;

    explicit Connectable(NodeIdentity identity);

    Connectable* mainModule() const
    { return static_cast<Connectable*>(Node::mainModule()); }
    bool isMainModule() const;
    std::span<Connectable* const> chainMembers(ChainSide side) const;
    std::span<Satellite* const> satellites() const
    { return satellites_; }

    struct UiMember {
        std::int64_t moduleId;
        NodeIdentity identity;
    };
    struct UiSeat {
        std::int64_t moduleId;
        NodeIdentity identity;
        int seat;
    };
    struct UiTopology {
        NodeIdentity identity;
        bool isMain;
        std::array<bool, 2> connected;
        std::array<std::vector<UiMember>, 2> members;
        std::int64_t mainModuleId;
        std::vector<UiSeat> seats;
    };
    UiTopology uiTopology() const;
    std::int64_t uiMainId() const override
    { return uiTopology().mainModuleId; }
    bool takeUiConnections(std::array<bool, 2>& connected) const;
    std::uint64_t publicationId() const
    { return publicationId_; }
    bool takeDefaultChainInsertionRequest();
    virtual void storePanelDefault() const {}
    void suppressDefaultChainInsertion();

    void fromJson(json_t* rootJ) override;
    void onAdd(const AddEvent& event) override;
    void onExpanderChange(const ExpanderChangeEvent& event) override;
    void onRemove(const RemoveEvent& event) override;

   protected:
    virtual void onMembersChange() {}

   private:
    friend class Satellite;
    void unpublishMainModule();
    void setChainConnected(ChainSide side, bool connected);
    void touchPublication();
    void publishUiTopology();
    static void reassess(Connectable* node);

    bool unavailable_ = false;
    bool added_ = false;
    bool deserializedBeforeAdd_ = false;
    bool suppressDefaultChainInsertion_ = false;
    bool defaultChainInsertionPending_ = false;
    std::array<bool, 2> chainConnected_{};
    std::vector<Connectable*> leftChain_;
    std::vector<Connectable*> rightChain_;
    std::vector<Satellite*> satellites_;
    std::uint64_t publicationId_ = 1;
    mutable helper::Latest<UiTopology> uiTopology_;
    mutable bool uiConnectionsChanged_ = false;
    template <class>
    friend class Main;
    std::uint32_t watchCounter_ = ~0U;
};

template <class Derived>
class Main : public Connectable {
   public:
    using Connectable::Connectable;
    void process(const ProcessArgs& args) override;

   protected:
    [[nodiscard]] bool controlsDue() noexcept
    { return controlTick(watchCounter_); }
};

template <class Derived>
void Main<Derived>::process(const ProcessArgs& args)
{
    static_assert(std::is_same_v<decltype(&Derived::process), void (Main::*)(const ProcessArgs&)>);
    unsigned word = notices_.load(std::memory_order_acquire);
    if (word != 0) [[unlikely]] { word |= notices_.exchange(0, std::memory_order_acq_rel); }
    static_cast<Derived*>(this)->route(args, Notices{word});
}
