#include "Bank.hpp"

[[gnu::always_inline]] inline void Bank::route(const ProcessArgs&, Notices notices)
{
    const bool due = controlsDue();
    if (notices.structural()) [[unlikely]] {
        adoptStructure();
        return;
    }
    if (due || observation_.live()) [[unlikely]] { follow(due); }
}

template class Main<Bank>;
