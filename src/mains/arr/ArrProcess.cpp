#include "Arr.hpp"

[[gnu::always_inline]] inline void Arr::route(const ProcessArgs&, Notices notices)
{
    const bool due = controlsDue();
    if (notices.structural()) [[unlikely]] {
        adoptStructure();
        return;
    }
    if (due || observation_.live()) [[unlikely]] { follow(due); }
}

template class Main<Arr>;
