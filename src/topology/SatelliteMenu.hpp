#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace rack {
namespace ui {
struct Menu;
}
namespace app {
struct ModuleWidget;
}
}  // namespace rack

class Satellite;

std::string homeLabel(const rack::app::ModuleWidget& home);

void appendHomeLabel(rack::ui::Menu* menu, const rack::app::ModuleWidget& home);

void requestSatelliteChoice(std::int64_t moduleId, const char* key, int index);

void requestSatelliteLink(Satellite& satellite, std::int64_t home, int seat);

void appendSatelliteMenu(rack::ui::Menu* menu, Satellite* satellite);

void appendSeatItems(rack::ui::Menu* menu,
                     const Satellite& satellite,
                     const std::function<std::string(int seat)>& label);
