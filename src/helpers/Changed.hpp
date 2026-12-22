#pragma once

namespace helper {

template <typename T>
struct Changed {
    T last{};

    bool take(const T& value)
    {
        if (value == last) { return false; }
        last = value;
        return true;
    }
};

}  // namespace helper
