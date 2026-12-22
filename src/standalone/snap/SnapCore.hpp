#pragma once

#include "../../plugin.hpp"

#include <array>
#include <cstdint>
#include <limits>

namespace snap {

struct Ratio {
    int num = 1;
    int den = 1;
};

enum class LengthMode : std::uint8_t { GateStart, Clock };

}  // namespace snap

class SnapCore {
   public:
    void configure(snap::Ratio on,
                   snap::Ratio length,
                   snap::LengthMode mode,
                   float strength) noexcept;
    void clear() noexcept;
    void realign() noexcept;
    void publish(rack::engine::Output& out) const noexcept;
    void process(rack::engine::Input& clock,
                 rack::engine::Input& in,
                 rack::engine::Output& out,
                 int channels,
                 float sampleTime) noexcept;

   private:
    using Tick = std::int64_t;
    static constexpr Tick kCycle = 720720;
    static constexpr int kSpans = 4;
    struct Time {
        Tick cycle = 0;
        double fraction = 0.0;
    };
    struct Span {
        Tick start = 0;
        Tick end = 0;
        Tick length = kCycle;
        snap::LengthMode mode = snap::LengthMode::GateStart;
        float strength = 1.0F;
    };
    struct Detector {
        rack::dsp::SchmittTrigger schmitt;
        float previous = std::numeric_limits<float>::quiet_NaN();
        rack::dsp::SchmittTrigger::Event process(float voltage) noexcept
        {
            if (voltage == previous) { return rack::dsp::SchmittTrigger::NONE; }
            previous = voltage;
            return schmitt.processEvent(voltage);
        }
    };
    struct Clock {
        Detector detector;
        Tick cycle = -kCycle;
        double rate = kUnknownRate;
        double rateBefore = kUnknownRate;
        double elapsed = 0.0;
        bool clocked = false;
        bool pulse = false;
        double from = 0.0;
    };
    struct Channel {
        Detector in;
        double wake = kUnknownRate;
        std::array<Span, kSpans> spans{};
        int count = 0;
        bool played = false;
        bool open = false;
        Tick openStart = 0;
        bool high = false;
    };

    static constexpr double kHold = 1e-6 * kCycle;
    static constexpr double kEpsilon = 1e-9 * kCycle;
    static constexpr double kUnknownRate = std::numeric_limits<double>::infinity();

    void resize(int channels, bool monoClock) noexcept;
    static bool reached(Time position, Tick time) noexcept;
    static Tick snap(Time time, Tick step) noexcept;
    static Tick endOf(Tick start, Time fall, const Span& span) noexcept;
    static Tick toward(Time now, Tick target, float strength) noexcept;
    void rise(Channel& channel, Time now) const noexcept;
    static void fall(Channel& channel, Time now) noexcept;
    static void land(Channel& channel, Time now, double from) noexcept;
    static void join(Channel& channel) noexcept;
    static bool advance(Channel& channel, Time now) noexcept;
    static Time position(const Clock& clock) noexcept;
    static double wake(const Channel& channel, const Clock& clock) noexcept;

    std::array<Channel, PORT_MAX_CHANNELS> channels_{};
    std::array<Clock, PORT_MAX_CHANNELS> clocks_{};
    int clockCount_ = 1;
    int active_ = 0;
    Tick on_ = kCycle;
    Tick length_ = kCycle;
    snap::LengthMode mode_ = snap::LengthMode::GateStart;
    float strength_ = 1.0F;
};
