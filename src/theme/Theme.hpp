#pragma once

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

struct json_t;

enum class ThemeId {
    Vapor,
    Dark,
    Light,
};

ThemeId parseTheme(std::string_view value) noexcept;
std::string_view themeName(ThemeId theme) noexcept;

ThemeId currentTheme() noexcept;
uint64_t themeRevision() noexcept;
bool setTheme(ThemeId theme);

std::string panelAsset(std::string_view moduleName);
std::string componentAsset(std::string_view fileName);

json_t* themeSettingsToJson();
void themeSettingsFromJson(json_t* rootJ);

struct Revision {
    uint64_t last = std::numeric_limits<uint64_t>::max();

    bool check() noexcept
    {
        const uint64_t now = themeRevision();
        if (last == now) { return false; }
        last = now;
        return true;
    }

    void setToCurrent() noexcept
    { last = themeRevision(); }
};
