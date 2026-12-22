#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace mft {

struct MidiDevice {
    int id = -1;
    std::string name;
};

inline bool isTwisterName(std::string_view name)
{
    return name.find("Midi Fighter Twister") != std::string_view::npos ||
           name.find("MIDI Fighter Twister") != std::string_view::npos;
}

inline MidiDevice matchDevice(std::string_view requested, const std::vector<MidiDevice>& devices)
{
    const bool discover = requested.empty() || isTwisterName(requested);
    MidiDevice match;
    int count = 0;
    for (const auto& device : devices) {
        if (!requested.empty() && device.name == requested) return device;
        if (discover && isTwisterName(device.name)) {
            match = device;
            ++count;
        }
    }
    if (count != 1) return {};
    return match;
}

}  // namespace mft
