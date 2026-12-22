#pragma once

#include <cstdint>

#include "../helpers/Latest.hpp"
#include "Connectable.hpp"

class Satellite : public Node {
   public:
    struct UiLink {
        std::int64_t home = -1;
        int seat = -1;
    };

    explicit Satellite(NodeIdentity identity) : Node(identity) {}

    void process(const ProcessArgs&) override {}
    void onPortChange(const PortChangeEvent&) override
    { noteMainStructure(); }

    Connectable* home() const
    { return static_cast<Connectable*>(mainModule()); }
    int seat() const
    { return seat_; }

    UiLink uiLink() const;
    std::int64_t uiMainId() const override
    { return uiLink().home; }

    json_t* toJson() override;
    void fromJson(json_t* rootJ) override;
    void onAdd(const AddEvent& event) override;
    void onRemove(const RemoveEvent& event) override;

   private:
    friend class Connectable;
    static void addHome(Connectable& home);
    static void removeHome(Connectable& home);
    static void settle();

    Connectable* chosenHome() const;
    int freeSeat(const Connectable& home) const;
    void link(Connectable* home);
    void bind(Connectable* home, int seat);

    std::int64_t linkedHome_ = -1;
    int linkedSeat_ = -1;
    int seat_ = -1;
    mutable helper::Latest<UiLink> uiLink_;
};
