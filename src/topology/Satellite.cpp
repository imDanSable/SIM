#include "Satellite.hpp"

#include <algorithm>
#include <vector>

namespace {
std::vector<Connectable*> homes;
std::vector<Satellite*> satellites;
}  // namespace

Satellite::UiLink Satellite::uiLink() const
{
    uiLink_.take();
    return uiLink_.value();
}

json_t* Satellite::toJson()
{
    json_t* rootJ = Node::toJson();
    json_object_set_new(rootJ, "home", json_integer(linkedHome_));
    json_object_set_new(rootJ, "seat", json_integer(linkedSeat_));
    return rootJ;
}

void Satellite::fromJson(json_t* rootJ)
{
    Node::fromJson(rootJ);
    if (const json_t* homeJ = json_object_get(rootJ, "home")) {
        linkedHome_ = json_integer_value(homeJ);
    }
    if (const json_t* seatJ = json_object_get(rootJ, "seat")) {
        linkedSeat_ = static_cast<int>(json_integer_value(seatJ));
    }
    if (std::find(satellites.begin(), satellites.end(), this) != satellites.end()) { settle(); }
}

void Satellite::onAdd(const AddEvent& event)
{
    Node::onAdd(event);
    satellites.push_back(this);
    settle();
}

void Satellite::onRemove(const RemoveEvent& event)
{
    bind(nullptr, -1);
    std::erase(satellites, this);
    settle();
    Node::onRemove(event);
}

void Satellite::addHome(Connectable& home)
{
    if (!isHome(home.identity())) { return; }
    homes.push_back(&home);
    settle();
}

void Satellite::removeHome(Connectable& home)
{
    if (std::erase(homes, &home) == 0) { return; }
    for (auto* satellite : satellites) {
        if (satellite->home() == &home) { satellite->bind(nullptr, -1); }
    }
    settle();
}

void Satellite::settle()
{
    for (auto* satellite : satellites) {
        if (satellite->home() != nullptr) { satellite->link(satellite->chosenHome()); }
    }
    for (auto* satellite : satellites) {
        if (satellite->home() == nullptr) { satellite->link(satellite->chosenHome()); }
    }
}

Connectable* Satellite::chosenHome() const
{
    const NodeIdentity homeIdentity = satelliteRule(identity())->home;
    Connectable* only = nullptr;
    int count = 0;
    for (auto* home : homes) {
        if (home->identity() != homeIdentity) { continue; }
        if (home->id == linkedHome_) { return home; }
        only = home;
        ++count;
    }
    return linkedHome_ < 0 && count == 1 ? only : nullptr;
}

int Satellite::freeSeat(const Connectable& home) const
{
    const auto taken = [&](int seat) {
        return std::any_of(
            home.satellites_.begin(), home.satellites_.end(), [&](const Satellite* other) {
                return other != this && other->identity() == identity() && other->seat_ == seat;
            });
    };
    const int seats = satelliteRule(identity())->seats;
    if (seats == SatelliteRule::kShared) { return 0; }
    if (linkedSeat_ >= 0 && linkedSeat_ < seats && !taken(linkedSeat_)) { return linkedSeat_; }
    for (int seat = 0; seat < seats; ++seat) {
        if (!taken(seat)) { return seat; }
    }
    return -1;
}

void Satellite::link(Connectable* home)
{
    const int seat = home != nullptr ? freeSeat(*home) : -1;
    bind(seat >= 0 ? home : nullptr, seat);
}

void Satellite::bind(Connectable* home, int seat)
{
    if (home != nullptr) {
        linkedHome_ = home->id;
        linkedSeat_ = seat;
    }
    auto* old = this->home();
    if (home == old && seat == seat_) { return; }
    if (old != nullptr) {
        std::erase(old->satellites_, this);
        for (auto& output : outputs) {
            output.setChannels(0);
        }
    }
    main_ = home;
    seat_ = seat;
    if (home != nullptr) { home->satellites_.push_back(this); }
    const auto notify = [](Connectable& changed) {
        changed.touchPublication();
        changed.publishUiTopology();
    };
    if (old != nullptr) { notify(*old); }
    if (home != nullptr && home != old) { notify(*home); }
    uiLink_.publish({home != nullptr ? home->id : -1, seat});
}
