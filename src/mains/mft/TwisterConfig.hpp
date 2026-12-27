#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace mft {

struct TwisterAddress {
    uint8_t channel{};
    uint8_t number{};
    bool operator==(const TwisterAddress&) const = default;
};

enum class SwitchAction : uint8_t {
    CcHold,
    CcToggle,
    NoteHold,
    NoteToggle,
    Reset,
    InvertedReset,
    FineAdjust,
    ShiftHold,
    ShiftToggle,
    Program,
    Disabled,
    McuButton
};
constexpr uint8_t kNote = 0;
constexpr uint8_t kAbsoluteCc = 1;
constexpr uint8_t kRelative = 2;
constexpr uint8_t kSwitchVelocity = 3;
constexpr uint8_t kMouseDrag = 4;
constexpr uint8_t kMouseScroll = 5;
constexpr uint8_t kProgramChange = 6;
constexpr uint8_t kMcuFader = 7;
constexpr uint8_t kVpot = 8;
constexpr uint8_t kDisabled = 9;

constexpr int detentOffset(int cc)
{ return cc - (cc < 64 ? 63 : 64); }

struct ControlFace {
    SwitchAction switchAction{};
    uint8_t knobColor{};
    uint8_t detentColor{};
    bool hasDetent{};
    bool isShiftSwitch() const
    { return switchAction == SwitchAction::ShiftHold || switchAction == SwitchAction::ShiftToggle; }
    bool isResetSwitch() const
    { return switchAction == SwitchAction::Reset || switchAction == SwitchAction::InvertedReset; }
    bool isMomentaryCc() const
    { return switchAction == SwitchAction::CcHold || isResetSwitch(); }
};

struct TwisterControl : ControlFace {
    TwisterAddress turn;
    TwisterAddress shift;
    TwisterAddress press;
    uint8_t encoderType{};
    bool superKnob{};
};

struct TwisterLayout {
    static constexpr int kPositions = 16;
    static constexpr int kBanks = 8;
    std::array<std::array<TwisterControl, kPositions>, kBanks> controls{};
    uint8_t bankCount{};
    bool suppressShiftSwitch{};
    bool palette64{};
    uint8_t systemChannel{};
    uint8_t encoderAnimationChannel{};
    uint8_t switchAnimationChannel{};
};

struct TwisterRequest {
    uint8_t bytes[8]{};
    uint8_t size{};
    bool empty() const
    { return size == 0; }
};

class TwisterConfig {
   public:
    enum class Status { Idle, Reading, Complete, Invalid, TimedOut };
    void timeout();
    Status status() const
    { return status_; }
    TwisterRequest start();
    TwisterRequest receive(std::span<const uint8_t> reply);
    const TwisterLayout* layout() const
    { return layout_.bankCount ? &layout_ : nullptr; }

   private:
    TwisterRequest invalid();
    uint8_t encoderTag() const;
    enum class Phase { Settings, Globals, FirstPart, SecondPart };
    Phase phase_ = Phase::Settings;
    Status status_ = Status::Idle;
    TwisterLayout pending_;
    TwisterLayout layout_;
    int position_{};
};

}  // namespace mft
