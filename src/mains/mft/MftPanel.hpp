#pragma once

#include "Mft.hpp"

namespace mft {

inline constexpr std::array kGestures{Mft::Gesture::Turn, Mft::Gesture::Shifted,
                                      Mft::Gesture::Press};

constexpr float kMiddle = 11.5F;

enum class Glyph { Shift, ShiftLock, Latched, Momentary, UnknownPress };

inline Glyph glyph(Mft::Gesture gesture, const std::optional<ControlFace>& face)
{
    const auto action = face ? face->switchAction : SwitchAction{};
    if (gesture == Mft::Gesture::Shifted)
        return action == SwitchAction::ShiftToggle ? Glyph::ShiftLock : Glyph::Shift;
    if (!face || face->isShiftSwitch()) return Glyph::UnknownPress;
    return action == SwitchAction::CcToggle ? Glyph::Latched : Glyph::Momentary;
}

struct Reading {
    std::string module, label, value, unit;
    std::optional<float> bar;
    std::optional<Glyph> glyph;
    const char* warning{};
};

struct Cell {
    std::array<std::optional<Reading>, kGestures.size()> readings{};
    std::optional<uint8_t> color;
    bool detent{};

    std::optional<Reading>& operator[](Mft::Gesture gesture)
    { return readings[static_cast<int>(gesture)]; }
    const std::optional<Reading>& operator[](Mft::Gesture gesture) const
    { return readings[static_cast<int>(gesture)]; }
};

struct OsdView {
    struct Item {
        int position;
        bool played;
        Cell cell;
    };
    int bank = -1;
    const char* status{};
    std::vector<Item> items;
};

struct Pad {
    using Gesture = Mft::Gesture;
    std::optional<ControlFace> face;
    std::array<Mft::Status, kGestures.size()> rows{};

    const Mft::Status& operator[](Gesture gesture) const
    { return rows[static_cast<int>(gesture)]; }

    Gesture secondary() const
    {
        if (face) return face->isShiftSwitch() ? Gesture::Shifted : Gesture::Press;
        const bool shift = (*this)[Gesture::Shifted].look() != Mft::Look::Off;
        const bool press = (*this)[Gesture::Press].look() != Mft::Look::Off;
        return shift && !press ? Gesture::Shifted : Gesture::Press;
    }

    Gesture shownSecondary(Gesture selected) const
    {
        const bool mapped = (*this)[selected].look() != Mft::Look::Off;
        return selected != Gesture::Turn && mapped ? selected : secondary();
    }

    Gesture reselect(Gesture selected, uint64_t visit) const
    {
        if (selected == Gesture::Turn) return selected;
        return (*this)[selected].bankVisit == visit ? shownSecondary(selected) : secondary();
    }

    Gesture gestureAt(rack::math::Vec fromCentre) const
    { return fromCentre.norm() < kMiddle ? secondary() : Gesture::Turn; }

    Gesture rowGesture(bool other, Gesture selected) const
    { return other ? shownSecondary(selected) : Gesture::Turn; }

    bool hasDetent() const
    { return face && face->hasDetent; }
};

struct Panel {
    using Gesture = Mft::Gesture;
    std::array<Pad, Mft::kPositions> pads{};

    struct Banks {
        int active = -1;
        int count{};
    } banks;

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
