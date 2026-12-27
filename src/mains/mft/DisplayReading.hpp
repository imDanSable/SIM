#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace mft {

inline std::string displayReading(std::string text, int decimals)
{
    if (decimals < 0) return text;
    std::string exponent;
    const auto e = text.find_first_of("eE");
    if (e != std::string::npos) {
        size_t first = e + 1;
        if (text[first] == '+' || text[first] == '-') ++first;
        if (first >= text.size() ||
            text.find_first_not_of("0123456789", first) != std::string::npos)
            return text;
        exponent = text.substr(e);
        text.resize(e);
    }
    const auto dot = text.find('.');
    if (dot == std::string::npos || text.size() <= dot + 1 + decimals) return text + exponent;
    const size_t sign = text.starts_with("−") ? 3 : text.starts_with('-') || text.starts_with('+');
    if (dot <= sign || text.find_first_not_of("0123456789", sign) != dot ||
        text.find_first_not_of("0123456789", dot + 1) != std::string::npos)
        return text + exponent;

    const auto end = dot + 1 + decimals;
    const bool up = text[end] >= '5';
    text.resize(end);
    if (up) {
        size_t i = end;
        while (i > sign) {
            char& digit = text[--i];
            if (digit == '.') continue;
            if (digit != '9') {
                ++digit;
                break;
            }
            digit = '0';
            if (i == sign) text.insert(sign, "1");
        }
    }
    while (text.back() == '0')
        text.pop_back();
    if (text.back() == '.') text.pop_back();
    return text.substr(sign) == "0" ? "0" : text + exponent;
}

inline std::string upperCase(std::string_view text)
{
    struct Range {
        unsigned first, last, step;
        int offset;
    };
    constexpr std::array kRanges{
        Range{0xB5, 0xB5, 1, 743},    Range{0xF7, 0xF7, 1, 0},      Range{0xE0, 0xFE, 1, -32},
        Range{0xFF, 0xFF, 1, 121},    Range{0x131, 0x131, 1, -232}, Range{0x101, 0x137, 2, -1},
        Range{0x13A, 0x148, 2, -1},   Range{0x14B, 0x177, 2, -1},   Range{0x17A, 0x17E, 2, -1},
        Range{0x17F, 0x17F, 1, -300}, Range{0x201, 0x21F, 2, -1},   Range{0x3AC, 0x3AC, 1, -38},
        Range{0x3AD, 0x3AF, 1, -37},  Range{0x3C2, 0x3C2, 1, -31},  Range{0x3B1, 0x3CB, 1, -32},
        Range{0x3CC, 0x3CC, 1, -64},  Range{0x3CD, 0x3CE, 1, -63},  Range{0x3D1, 0x3D1, 1, -57},
        Range{0x3D5, 0x3D5, 1, -47},  Range{0x430, 0x44F, 1, -32},  Range{0x450, 0x45F, 1, -80},
        Range{0x461, 0x481, 2, -1},   Range{0x48B, 0x4BF, 2, -1},   Range{0x4C2, 0x4CE, 2, -1},
        Range{0x4CF, 0x4CF, 1, -15},  Range{0x4D1, 0x52F, 2, -1},
    };
    std::string result;
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned lead = static_cast<unsigned char>(text[i]);
        const unsigned next = i + 1 < text.size() ? static_cast<unsigned char>(text[i + 1]) : 0;
        if (lead < 0xC2 || lead > 0xDF || (next & 0xC0) != 0x80) {
            result += static_cast<char>(lead >= 'a' && lead <= 'z' ? lead - 32 : lead);
            continue;
        }
        ++i;
        unsigned letter = (lead & 0x1F) << 6 | (next & 0x3F);
        if (letter == 0xDF) {
            result += "SS";
            continue;
        }
        for (const auto& range : kRanges) {
            if (letter < range.first || letter > range.last ||
                (letter - range.first) % range.step != 0)
                continue;
            letter += range.offset;
            break;
        }
        if (letter >= 0x80) {
            result += static_cast<char>(0xC0 | letter >> 6);
            letter = 0x80 | (letter & 0x3F);
        }
        result += static_cast<char>(letter);
    }
    return result;
}

inline std::string displayField(std::string_view text, bool caps, int limit)
{
    std::string result = caps ? upperCase(text) : std::string(text);
    if (limit <= 0) return result;
    for (size_t i = 0; i < result.size(); ++i)
        if ((result[i] & 0xC0) != 0x80 && limit-- == 0) result.resize(i);
    return result;
}

inline std::string displayUnit(std::string_view unit, bool caps, int limit)
{
    const auto spaces = std::min(unit.find_first_not_of(' '), unit.size());
    return std::string(unit.substr(0, spaces)) + displayField(unit.substr(spaces), caps, limit);
}

}  // namespace mft
