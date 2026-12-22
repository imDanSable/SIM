#include "Connectable.hpp"

#include "Satellite.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace {
constexpr std::uint8_t kLeft = 0;
constexpr std::uint8_t kRight = 1;

Connectable* adjacent(Connectable* node, std::uint8_t side)
{ return dynamic_cast<Connectable*>(node->getExpander(side).module); }
}  // namespace

Connectable::Connectable(NodeIdentity identity)
    : Node(identity), bindingIdentity(nextBindingIdentity.fetch_add(1, std::memory_order_relaxed))
{
    main_ = this;
    publishUiTopology();
}

bool Connectable::isMainModule() const
{ return main_ == this; }

Connectable::UiTopology Connectable::uiTopology() const
{
    uiConnectionsChanged_ |= uiTopology_.take();
    return uiTopology_.value();
}

bool Connectable::takeUiConnections(std::array<bool, 2>& connected) const
{
    uiConnectionsChanged_ |= uiTopology_.take();
    if (!std::exchange(uiConnectionsChanged_, false)) { return false; }
    connected = uiTopology_.value().connected;
    return true;
}

void Connectable::publishUiTopology()
{
    UiTopology result{identity(), isMainModule(), chainConnected_, {}, -1, {}};
    if (main_ != nullptr && !unavailable_ && canBeMainModule(main_->identity())) {
        result.mainModuleId = main_->id;
    }
    for (const auto* satellite : satellites_) {
        result.seats.push_back({satellite->id, satellite->identity(), satellite->seat()});
    }
    if (result.isMain) {
        for (const auto side : {ChainSide::Left, ChainSide::Right}) {
            auto& copies = result.members[static_cast<std::size_t>(side)];
            for (const auto* member : chainMembers(side)) {
                copies.push_back({member->id, member->identity()});
            }
        }
    }
    uiTopology_.publish(result);
}

std::span<Connectable* const> Connectable::chainMembers(ChainSide side) const
{
    if (!isMainModule()) { return {}; }
    return side == ChainSide::Left ? std::span<Connectable* const>(leftChain_)
                                   : std::span<Connectable* const>(rightChain_);
}

bool Connectable::takeDefaultChainInsertionRequest()
{ return std::exchange(defaultChainInsertionPending_, false); }

void Connectable::suppressDefaultChainInsertion()
{
    suppressDefaultChainInsertion_ = true;
    defaultChainInsertionPending_ = false;
}

void Connectable::fromJson(json_t* rootJ)
{
    if (!added_) { deserializedBeforeAdd_ = true; }
    Node::fromJson(rootJ);
}

void Connectable::onAdd(const AddEvent& event)
{
    Module::onAdd(event);
    watchCounter_ = static_cast<std::uint32_t>(id);
    added_ = true;
    unavailable_ = false;
    defaultChainInsertionPending_ = !deserializedBeforeAdd_ && !suppressDefaultChainInsertion_;
    publishUiTopology();
    Satellite::addHome(*this);
}

void Connectable::setChainConnected(ChainSide side, bool connected)
{
    const auto index = static_cast<std::size_t>(side);
    chainConnected_.at(index) = connected;
}

void Connectable::touchPublication()
{
    ++publicationId_;
    if (publicationId_ == 0) { ++publicationId_; }
    onMembersChange();
    noteStructureChange();
}

void Connectable::unpublishMainModule()
{
    setChainConnected(ChainSide::Left, false);
    setChainConnected(ChainSide::Right, false);
    for (std::size_t index = 0; index < leftChain_.size(); ++index) {
        auto* node = leftChain_[index];
        if (node->main_ == this) {
            node->setChainConnected(ChainSide::Left, false);
            node->setChainConnected(ChainSide::Right, false);
            node->main_ = nullptr;
            node->publishUiTopology();
        }
    }
    for (std::size_t index = 0; index < rightChain_.size(); ++index) {
        auto* node = rightChain_[index];
        if (node->main_ == this) {
            node->setChainConnected(ChainSide::Left, false);
            node->setChainConnected(ChainSide::Right, false);
            node->main_ = nullptr;
            node->publishUiTopology();
        }
    }
    if (main_ == this) { main_ = nullptr; }
    leftChain_.clear();
    rightChain_.clear();
    touchPublication();
    publishUiTopology();
}

void Connectable::reassess(Connectable* node)
{
    if (node == nullptr || node->unavailable_) { return; }

    auto* first = node;
    while (auto* left = adjacent(first, kLeft)) {
        if (left->unavailable_) { break; }
        if (adjacent(left, kRight) != first) { return; }
        first = left;
    }

    std::vector<Connectable*> topology;
    std::vector<NodeIdentity> identities;
    for (auto* current = first; current != nullptr;) {
        topology.push_back(current);
        identities.push_back(current->identity());

        auto* right = adjacent(current, kRight);
        if (right == nullptr || right->unavailable_) { break; }
        if (adjacent(right, kLeft) != current) { return; }
        current = right;
    }

    std::vector<Connectable*> mainModules;
    for (std::size_t index = 0; index < topology.size(); ++index) {
        auto* member = topology[index];
        auto* mainModule = member->mainModule();
        if (mainModule == nullptr) { continue; }
        if (std::find(mainModules.begin(), mainModules.end(), mainModule) == mainModules.end()) {
            mainModules.push_back(mainModule);
        }
    }
    for (std::size_t index = 0; index < mainModules.size(); ++index) {
        mainModules[index]->unpublishMainModule();
    }
    for (std::size_t index = 0; index < topology.size(); ++index) {
        topology[index]->setChainConnected(ChainSide::Left, false);
        topology[index]->setChainConnected(ChainSide::Right, false);
    }

    const auto chains = planChains(identities);
    for (std::size_t chainIndex = 0; chainIndex < chains.size(); ++chainIndex) {
        const auto& chain = chains[chainIndex];
        auto* mainModule = topology.at(chain.mainModule);
        mainModule->main_ = mainModule;
        mainModule->leftChain_.reserve(chain.left.size());
        for (std::size_t index = 0; index < chain.left.size(); ++index) {
            auto* member = topology.at(chain.left[index]);
            member->main_ = mainModule;
            mainModule->leftChain_.push_back(member);
        }
        mainModule->rightChain_.reserve(chain.right.size());
        for (std::size_t index = 0; index < chain.right.size(); ++index) {
            auto* member = topology.at(chain.right[index]);
            member->main_ = mainModule;
            mainModule->rightChain_.push_back(member);
        }
        mainModule->touchPublication();
    }

    for (std::size_t index = 1; index < topology.size(); ++index) {
        auto* left = topology.at(index - 1);
        auto* right = topology.at(index);
        if (left->main_ != nullptr && left->main_ == right->main_) {
            left->setChainConnected(ChainSide::Right, true);
            right->setChainConnected(ChainSide::Left, true);
        }
    }
    for (auto* member : topology) {
        member->publishUiTopology();
    }
}

void Connectable::onExpanderChange(const ExpanderChangeEvent& event)
{
    if (unavailable_) { return; }

    auto* neighbor = adjacent(this, event.side);
    if (neighbor == nullptr && !chainConnected_.at(event.side) && mainModule() != nullptr) {
        return;
    }
    auto* oldMainModule = mainModule();
    auto* neighborMainModule = neighbor != nullptr ? neighbor->mainModule() : nullptr;
    if (oldMainModule != nullptr) { oldMainModule->unpublishMainModule(); }
    if (neighborMainModule != nullptr && neighborMainModule != oldMainModule) {
        neighborMainModule->unpublishMainModule();
    }
    reassess(this);
}

void Connectable::onRemove(const RemoveEvent& event)
{
    auto* left = adjacent(this, kLeft);
    auto* right = adjacent(this, kRight);
    auto* oldMainModule = mainModule();

    unavailable_ = true;
    if (oldMainModule != nullptr) { oldMainModule->unpublishMainModule(); }
    reassess(left);
    reassess(right);
    publishUiTopology();
    Satellite::removeHome(*this);
    Module::onRemove(event);
}
