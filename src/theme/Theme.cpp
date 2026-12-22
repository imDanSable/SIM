#include "Theme.hpp"

#include <rack.hpp>

namespace {

struct ThemeState {
    ThemeId selectedTheme = ThemeId::Vapor;
    uint64_t selectedThemeRevision = 0;
};

ThemeState& themeState()
{
    static ThemeState state;
    return state;
}

}  // namespace

ThemeId parseTheme(std::string_view value) noexcept
{
    if (value == "dark") { return ThemeId::Dark; }
    if (value == "light") { return ThemeId::Light; }
    return ThemeId::Vapor;
}

std::string_view themeName(ThemeId theme) noexcept
{
    switch (theme) {
        case ThemeId::Dark: return "dark";
        case ThemeId::Light: return "light";
        case ThemeId::Vapor:
        default: return "vapor";
    }
}

ThemeId currentTheme() noexcept
{ return themeState().selectedTheme; }

uint64_t themeRevision() noexcept
{ return themeState().selectedThemeRevision; }

bool setTheme(ThemeId theme)
{
    ThemeState& state = themeState();
    if (theme == state.selectedTheme) { return false; }
    state.selectedTheme = theme;
    ++state.selectedThemeRevision;
    return true;
}

std::string panelAsset(std::string_view moduleName)
{
    return "res/panels/" + std::string(themeName(currentTheme())) + "/" + std::string(moduleName) +
           ".svg";
}

std::string componentAsset(std::string_view fileName)
{ return "res/components/" + std::string(themeName(currentTheme())) + "/" + std::string(fileName); }

json_t* themeSettingsToJson()
{
    json_t* rootJ = json_object();
    const std::string name{themeName(currentTheme())};
    json_object_set_new(rootJ, "theme", json_string(name.c_str()));
    return rootJ;
}

void themeSettingsFromJson(json_t* rootJ)
{
    const json_t* themeJ = rootJ != nullptr ? json_object_get(rootJ, "theme") : nullptr;
    if (themeJ == nullptr || !json_is_string(themeJ)) {
        setTheme(ThemeId::Vapor);
        return;
    }
    setTheme(parseTheme(json_string_value(themeJ)));
}
