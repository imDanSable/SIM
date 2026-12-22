#pragma once

#include <string>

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

}  // namespace mft
