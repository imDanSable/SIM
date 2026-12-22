#include "SnapCore.hpp"

#include "../../helpers/ResetDetector.hpp"

#include <algorithm>
#include <cmath>

namespace {

std::int64_t floorDiv(std::int64_t value, std::int64_t divisor) noexcept
{
    const std::int64_t quotient = value / divisor;
    return quotient * divisor > value ? quotient - 1 : quotient;
}

}  // namespace

void SnapCore::configure(snap::Ratio on,
                         snap::Ratio length,
                         snap::LengthMode mode,
                         float strength) noexcept
{
    on_ = kCycle / on.den * on.num;
    length_ = kCycle / length.den * length.num;
    mode_ = mode;
    strength_ = strength;
}

void SnapCore::clear() noexcept
{
    channels_.fill(Channel{});
    clocks_.fill(Clock{});
    clockCount_ = 1;
    active_ = 0;
}

void SnapCore::realign() noexcept
{
    for (auto& channel : channels_) {
        channel = Channel{.in = channel.in, .wake = 0.0, .high = channel.high};
    }
    for (auto& clock : clocks_) {
        const bool landed = clock.clocked && clock.elapsed <= helper::kResetWindowSeconds;
        clock.cycle = landed ? 0 : -kCycle;
        clock.clocked = landed;
        if (landed) { clock.rate = clock.rateBefore; }
    }
}

void SnapCore::publish(rack::engine::Output& out) const noexcept
{
    for (int c = 0; c < out.getChannels(); ++c) {
        out.setVoltage(channels_[static_cast<std::size_t>(c)].high ? 10.0F : 0.0F, c);
    }
}

void SnapCore::resize(int channels, bool monoClock) noexcept
{
    if (clockCount_ == 1 && !monoClock) {
        for (int c = 1; c < channels; ++c) {
            clocks_[static_cast<std::size_t>(c)] = clocks_[0];
        }
        clockCount_ = channels;
    }
    else if (clockCount_ > 1) {
        for (int c = active_; c < channels; ++c) {
            clocks_[static_cast<std::size_t>(c)] = monoClock ? clocks_[0] : Clock{};
        }
        clockCount_ = channels;
    }
    for (int c = channels; c < active_; ++c) {
        channels_[static_cast<std::size_t>(c)] = Channel{};
        clocks_[static_cast<std::size_t>(c)] = Clock{};
    }
    active_ = channels;
}

void SnapCore::process(rack::engine::Input& clock,
                       rack::engine::Input& in,
                       rack::engine::Output& out,
                       int channels,
                       float sampleTime) noexcept
{
    if (channels != active_ || (clockCount_ == 1 && !clock.isMonophonic())) {
        resize(channels, clock.isMonophonic());
    }
    const int clockCount = clockCount_;
    for (int c = 0; c < clockCount; ++c) {
        auto& tick = clocks_[static_cast<std::size_t>(c)];
        tick.pulse =
            tick.detector.process(clock.getPolyVoltage(c)) == rack::dsp::SchmittTrigger::TRIGGERED;
        if (tick.pulse) {
            tick.from = (tick.elapsed - sampleTime) * tick.rate;
            tick.rateBefore = tick.rate;
            if (tick.clocked) { tick.rate = 1.0 / tick.elapsed; }
            tick.clocked = true;
            tick.elapsed = 0.0;
            tick.cycle += kCycle;
        }
    }
    const Clock* clockState = clocks_.data();
    const int clockStride = clockCount == 1 ? 0 : 1;
    for (int c = 0; c < channels; ++c) {
        auto& channel = channels_[static_cast<std::size_t>(c)];
        const auto& tick = *clockState;
        const auto edge = channel.in.process(in.getPolyVoltage(c));
        if (tick.pulse || edge != rack::dsp::SchmittTrigger::NONE || tick.elapsed >= channel.wake) {
            const Time now = position(tick);
            if (tick.pulse) { land(channel, now, tick.from); }
            if (edge == rack::dsp::SchmittTrigger::TRIGGERED && tick.rate != kUnknownRate) {
                rise(channel, now);
            }
            else if (edge == rack::dsp::SchmittTrigger::UNTRIGGERED) {
                fall(channel, now);
            }
            const bool high = advance(channel, now);
            if (high != channel.high) {
                channel.high = high;
                if (out.isConnected()) { out.setVoltage(high ? 10.0F : 0.0F, c); }
            }
            channel.wake = wake(channel, tick);
        }
        clockState += clockStride;
    }
    clocks_[0].elapsed += sampleTime;
    if (clockCount > 1) {
        for (int c = 1; c < clockCount; ++c) {
            clocks_[static_cast<std::size_t>(c)].elapsed += sampleTime;
        }
    }
}

SnapCore::Time SnapCore::position(const Clock& clock) noexcept
{
    const double fraction =
        clock.elapsed == 0.0 ? 0.0 : std::min(clock.elapsed * clock.rate * kCycle, kCycle - kHold);
    return {clock.cycle, clock.clocked ? fraction : kCycle - kHold};
}

double SnapCore::wake(const Channel& channel, const Clock& clock) noexcept
{
    if (channel.count == 0 || (channel.played && channel.open && channel.count == 1)) {
        return kUnknownRate;
    }
    const Tick next = channel.played ? channel.spans[0].end : channel.spans[0].start;
    const Tick offset = next - clock.cycle;
    if (offset < 0) { return 0.0; }
    if (offset > kCycle - kHold + kEpsilon) { return kUnknownRate; }
    return (static_cast<double>(offset) - kEpsilon) / (clock.rate * kCycle);
}

bool SnapCore::reached(Time position, Tick time) noexcept
{ return static_cast<double>(position.cycle - time) + position.fraction >= -kEpsilon; }

SnapCore::Tick SnapCore::snap(Time time, Tick step) noexcept
{
    const Tick base = floorDiv(time.cycle, step);
    const double offset = static_cast<double>(time.cycle - base * step) + time.fraction;
    return (base + static_cast<Tick>(std::ceil((offset - kEpsilon) / step))) * step;
}

void SnapCore::rise(Channel& channel, Time now) const noexcept
{
    const Tick target = snap(now, on_);
    const Tick start = toward(now, target, strength_);
    Span gate{start, start, length_, mode_, strength_};
    if (channel.count == kSpans) {
        const Span last = channel.spans[static_cast<std::size_t>(--channel.count)];
        gate.start = last.start;
        gate.end = std::max(start, last.end);
    }
    channel.spans[static_cast<std::size_t>(channel.count++)] = gate;
    join(channel);
    channel.open = true;
    channel.openStart = target;
}

void SnapCore::join(Channel& channel) noexcept
{
    int kept = 0;
    for (int i = 1; i < channel.count; ++i) {
        Span span = channel.spans[static_cast<std::size_t>(i)];
        const Span& last = channel.spans[static_cast<std::size_t>(kept)];
        if (last.end >= span.start) {
            span.start = last.start;
            span.end = std::max(span.end, last.end);
        }
        else {
            ++kept;
        }
        channel.spans[static_cast<std::size_t>(kept)] = span;
    }
    channel.count = std::min(channel.count, kept + 1);
}

SnapCore::Tick SnapCore::endOf(Tick start, Time fall, const Span& span) noexcept
{
    const Tick length = span.length;
    const Tick end =
        span.mode == snap::LengthMode::GateStart
            ? start + std::max(length, snap({fall.cycle - start, fall.fraction}, length))
            : std::max((floorDiv(start, length) + 1) * length, snap(fall, length));
    return toward(fall, end, span.strength);
}

SnapCore::Tick SnapCore::toward(Time now, Tick target, float strength) noexcept
{
    const double ahead = static_cast<double>(target - now.cycle) - now.fraction;
    return target - static_cast<Tick>(std::ceil((1.0 - strength) * ahead));
}

void SnapCore::fall(Channel& channel, Time now) noexcept
{
    if (!channel.open) { return; }
    channel.open = false;
    Span& span = channel.spans[static_cast<std::size_t>(channel.count - 1)];
    const Tick end = endOf(channel.openStart, now, span);
    if (end > span.end) { span.end = end; }
}

void SnapCore::land(Channel& channel, Time now, double from) noexcept
{
    const int closed = channel.count - (channel.open ? 1 : 0);
    for (int i = 0; i < closed; ++i) {
        Span& span = channel.spans[static_cast<std::size_t>(i)];
        if (now.cycle > span.end) { span.end = endOf(now.cycle, now, span); }
    }
    if (!reached({now.cycle - kCycle, from * kCycle}, channel.openStart) &&
        now.cycle > channel.openStart) {
        channel.openStart = now.cycle;
    }
    join(channel);
}

bool SnapCore::advance(Channel& channel, Time now) noexcept
{
    while (channel.count > 0 && channel.played && !(channel.open && channel.count == 1) &&
           reached(now, channel.spans[0].end)) {
        std::move(channel.spans.begin() + 1, channel.spans.begin() + channel.count,
                  channel.spans.begin());
        --channel.count;
        channel.played = false;
    }
    const bool high = channel.count > 0 && reached(now, channel.spans[0].start);
    channel.played = channel.played || high;
    return high;
}
