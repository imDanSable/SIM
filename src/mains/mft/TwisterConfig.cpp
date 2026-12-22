#include "TwisterConfig.hpp"

#include <algorithm>

namespace mft {
namespace {

constexpr uint8_t kHeader[]{0xf0, 0, 1, 0x79};

TwisterRequest request(uint8_t command, uint8_t subcommand, uint8_t tag = 0)
{
    TwisterRequest result;
    std::copy(std::begin(kHeader), std::end(kHeader), result.bytes);
    result.bytes[4] = command;
    result.bytes[5] = subcommand;
    result.bytes[6] = tag;
    result.size = command == 2 ? 7 : 8;
    result.bytes[result.size - 1] = 0xf7;
    return result;
}

bool frame(std::span<const uint8_t> bytes, size_t size, uint8_t command, uint8_t subcommand)
{
    return bytes.size() == size && bytes.back() == 0xf7 &&
           std::equal(std::begin(kHeader), std::end(kHeader), bytes.begin()) &&
           bytes[4] == command && bytes[5] == subcommand &&
           std::all_of(bytes.begin() + 6, bytes.end() - 1, [](uint8_t b) { return b < 128; });
}

bool tags(std::span<const uint8_t> pairs, uint8_t first)
{
    for (size_t i = 0; i < pairs.size(); i += 2)
        if (pairs[i] != first++) return false;
    return true;
}

bool encoderPart(std::span<const uint8_t> bytes, uint8_t tag, uint8_t part)
{
    const uint8_t size = part == 1 ? 24 : 6;
    return frame(bytes, 11 + size, 4, 0) && bytes[6] == tag && bytes[7] == part && bytes[8] == 2 &&
           bytes[9] == size && tags(bytes.subspan(10, size), part == 1 ? 10 : 22);
}

bool channel(uint8_t value)
{ return value >= 1 && value <= 16; }

}  // namespace

void TwisterConfig::timeout()
{
    if (status_ == Status::Reading) status_ = Status::TimedOut;
}

TwisterRequest TwisterConfig::invalid()
{
    status_ = Status::Invalid;
    return {};
}

TwisterRequest TwisterConfig::start()
{
    pending_ = {};
    status_ = Status::Reading;
    phase_ = Phase::Settings;
    return request(3, 5);
}

uint8_t TwisterConfig::encoderTag() const
{ return position_ + 1 == pending_.bankCount * TwisterLayout::kPositions ? 0 : position_ + 1; }

TwisterRequest TwisterConfig::receive(std::span<const uint8_t> reply)
{
    if (status_ != Status::Reading) return {};
    if ((phase_ == Phase::Settings || phase_ == Phase::Globals) &&
        (frame(reply, 35, 4, 0) || frame(reply, 17, 4, 0) || frame(reply, 11, 4, 0)))
        return {};

    switch (phase_) {
        case Phase::Settings:
            if (!frame(reply, 12, 3, 5) || reply[6] != 1 || reply[7] >= 8 || reply[8] != 8 ||
                (reply[9] != 4 && reply[9] != 8) || reply[10] != 8)
                return invalid();
            pending_.bankCount = reply[9];
            phase_ = Phase::Globals;
            return request(2, 0);
        case Phase::Globals:
            if (!frame(reply, 49, 2, 1) || !tags(reply.subspan(6, 20), 0) ||
                !tags(reply.subspan(26, 22), 31) || !channel(reply[7]) || !channel(reply[33]) ||
                !channel(reply[35]) || (reply[47] != 1 && reply[47] != 2))
                return invalid();
            pending_.palette64 = reply[31] == 1;
            pending_.systemChannel = reply[7] - 1;
            pending_.encoderAnimationChannel = reply[33] - 1;
            pending_.switchAnimationChannel = reply[35] - 1;
            pending_.suppressShiftSwitch = reply[47] == 2;
            position_ = 0;
            break;
        case Phase::FirstPart: {
            if (!encoderPart(reply, encoderTag(), 1)) return invalid();
            const auto detent = reply[11];
            const auto action = reply[15];
            const auto pressChannel = reply[17];
            const auto reserved = reply[21];
            const auto turnChannel = reply[23];
            const auto encoderType = reply[27];
            if (detent > 1 || action > 15 || !channel(pressChannel) || reserved != 0 ||
                !channel(turnChannel) || encoderType > 15)
                return invalid();

            auto& control = pending_.controls[position_ / TwisterLayout::kPositions]
                                             [position_ % TwisterLayout::kPositions];
            control.hasDetent = detent != 0;
            control.detentColor = reply[33];
            control.switchAction = static_cast<SwitchAction>(action);
            control.press = {static_cast<uint8_t>(pressChannel - 1), reply[19]};
            control.turn = {static_cast<uint8_t>(turnChannel - 1), reply[25]};
            control.encoderType = encoderType;
            constexpr int kMf64PaletteOffset = 128;
            control.knobColor = reply[31] + (pending_.palette64 ? kMf64PaletteOffset : 0);
            phase_ = Phase::SecondPart;
            return {};
        }
        case Phase::SecondPart: {
            if (!encoderPart(reply, encoderTag(), 2)) return invalid();
            const auto superKnob = reply[13];
            const auto shiftChannel = reply[15];
            if (superKnob > 1 || !channel(shiftChannel)) return invalid();
            auto& control = pending_.controls[position_ / TwisterLayout::kPositions]
                                             [position_ % TwisterLayout::kPositions];
            control.superKnob = superKnob != 0;
            const auto type = control.encoderType;
            const bool relative =
                type == kRelative || type == kMouseDrag || type == kMouseScroll || type == kVpot;
            const auto number = pending_.suppressShiftSwitch && control.isShiftSwitch() && !relative
                                    ? control.press.number
                                    : control.turn.number;
            control.shift = {static_cast<uint8_t>(shiftChannel - 1), number};
            if (++position_ == pending_.bankCount * TwisterLayout::kPositions) {
                status_ = Status::Complete;
                layout_ = pending_;
                return {};
            }
            break;
        }
    }
    phase_ = Phase::FirstPart;
    return request(4, 1, encoderTag());
}

}  // namespace mft
