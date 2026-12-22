#pragma once

#include "Mft.hpp"

namespace mft {

inline constexpr std::array kGestures{Mft::Gesture::Turn, Mft::Gesture::Shifted,
                                      Mft::Gesture::Press};

struct Pad {
    using Gesture = Mft::Gesture;
    std::optional<ControlFace> face;
    std::array<Mft::Status, kGestures.size()> rows{};

    const Mft::Status& operator[](Gesture gesture) const
    { return rows[static_cast<int>(gesture)]; }

    std::optional<Gesture> secondary() const
    {
        if (face) return face->isShiftSwitch() ? Gesture::Shifted : Gesture::Press;
        const bool shift = (*this)[Gesture::Shifted].look() != Mft::Look::Off;
        const bool press = (*this)[Gesture::Press].look() != Mft::Look::Off;
        if (shift == press) return std::nullopt;
        return shift ? Gesture::Shifted : Gesture::Press;
    }

    Gesture gestureForHalf(bool right, Gesture selected) const
    { return right ? secondary().value_or(selected) : Gesture::Turn; }
};

struct Panel {
    using Gesture = Mft::Gesture;
    std::array<Pad, Mft::kPositions> pads{};

    int nextFree(int position, Gesture gesture) const
    {
        for (int offset = 1; offset < Mft::kPositions; ++offset) {
            const int candidate = (position + offset) % Mft::kPositions;
            const auto& next = pads[candidate][gesture];
            if (next.canLearn() && !next.conflict && next.moduleId < 0) return candidate;
        }
        return -1;
    }

    struct Issues {
        int count{};
        int position = -1;
        Gesture gesture{};
    };

    Issues issues(int position, Gesture gesture) const
    {
        Issues result;
        if (pads[position][gesture].bank < 0) return result;
        constexpr int kRows = kGestures.size();
        constexpr int kTotal = Mft::kPositions * kRows;
        const int from = position * kRows + static_cast<int>(gesture);
        for (int offset = 1; offset <= kTotal; ++offset) {
            const int i = (from + offset) % kTotal;
            if (pads[i / kRows].rows[i % kRows].look() != Mft::Look::Error) continue;
            if (!result.count) {
                result.position = i / kRows;
                result.gesture = kGestures[i % kRows];
            }
            ++result.count;
        }
        return result;
    }
};

}  // namespace mft
