#include "SatelliteMenu.hpp"

#include <cstdio>

#include "ControlNotice.hpp"
#include "Satellite.hpp"

namespace {
Satellite* satelliteOf(std::int64_t moduleId)
{
    if (APP == nullptr || APP->scene == nullptr || APP->scene->rack == nullptr) { return nullptr; }
    auto* widget = APP->scene->rack->getModule(moduleId);
    return widget != nullptr ? dynamic_cast<Satellite*>(widget->module) : nullptr;
}

std::uint64_t seatsTakenByOthers(const Satellite& satellite)
{
    const auto* homeWidget = mainWidgetOf(&satellite);
    const auto* home =
        homeWidget != nullptr ? dynamic_cast<const Connectable*>(homeWidget->module) : nullptr;
    if (home == nullptr) { return 0; }
    std::uint64_t taken = 0;
    for (const auto& held : home->uiTopology().seats) {
        if (held.identity == satellite.identity() && held.moduleId != satellite.id) {
            taken |= 1ULL << static_cast<unsigned>(held.seat);
        }
    }
    return taken;
}

void changeSatellite(Satellite& satellite, const char* name, const auto& edit)
{
    json_t* oldJ = APP->engine->moduleToJson(&satellite);
    json_t* requestJ = json_deep_copy(oldJ);
    edit(requestJ);
    APP->engine->moduleFromJson(&satellite, requestJ);
    json_decref(requestJ);
    json_t* newJ = APP->engine->moduleToJson(&satellite);
    if (json_equal(oldJ, newJ) != 0) {
        json_decref(oldJ);
        json_decref(newJ);
        return;
    }
    auto* action = new rack::history::ModuleChange;
    action->name = name;
    action->moduleId = satellite.id;
    action->oldModuleJ = oldJ;
    action->newModuleJ = newJ;
    APP->history->push(action);
}
}  // namespace

std::string homeLabel(const rack::app::ModuleWidget& home)
{
    const auto id = static_cast<std::uint64_t>(home.module != nullptr ? home.module->id : 0);
    std::array<char, 8> hash{};
    std::snprintf(hash.data(), hash.size(), "%04X",
                  static_cast<unsigned>((id ^ (id >> 16U) ^ (id >> 32U)) & 0xFFFFU));
    return home.model->name + " · " + hash.data();
}

void appendHomeLabel(rack::ui::Menu* menu, const rack::app::ModuleWidget& home)
{
    menu->addChild(new rack::ui::MenuSeparator);
    menu->addChild(rack::createMenuLabel(homeLabel(home)));
}

void requestSatelliteLink(Satellite& satellite, std::int64_t home, int seat)
{
    changeSatellite(satellite, "change satellite link", [=](json_t* request) {
        json_object_set_new(request, "home", json_integer(home));
        json_object_set_new(request, "seat", json_integer(seat));
    });
}

void requestSatelliteChoice(std::int64_t moduleId, const char* key, int index)
{
    if (auto* source = satelliteOf(moduleId)) {
        changeSatellite(*source, "change satellite output", [=](json_t* request) {
            json_object_set_new(json_object_get(request, "data"), key, json_integer(index));
        });
    }
}

void appendSatelliteMenu(rack::ui::Menu* menu, Satellite* satellite)
{
    if (menu == nullptr || satellite == nullptr || APP->scene == nullptr ||
        APP->scene->rack == nullptr) {
        return;
    }
    const auto* rule = satelliteRule(satellite->identity());
    const auto link = satellite->uiLink();
    const auto self = satellite->id;
    menu->addChild(new rack::ui::MenuSeparator);
    menu->addChild(rack::createMenuLabel("Home"));
    for (auto* widget : APP->scene->rack->getModules()) {
        const auto* home = dynamic_cast<const Connectable*>(widget->module);
        if (home == nullptr || home->identity() != rule->home) { continue; }
        const auto homeId = home->id;
        menu->addChild(rack::createCheckMenuItem(
            homeLabel(*widget), "", [=] { return link.home == homeId; },
            [=] {
                if (auto* source = satelliteOf(self)) {
                    requestSatelliteLink(*source, homeId, link.seat);
                }
            }));
    }
}

void appendSeatItems(rack::ui::Menu* menu,
                     const Satellite& satellite,
                     const std::function<std::string(int seat)>& label)
{
    const auto link = satellite.uiLink();
    if (link.home < 0) { return; }
    const auto taken = seatsTakenByOthers(satellite);
    const auto self = satellite.id;
    for (int seat = 0; seat < satelliteRule(satellite.identity())->seats; ++seat) {
        menu->addChild(rack::createCheckMenuItem(
            label(seat), "", [=] { return link.seat == seat; },
            [=] {
                if (auto* source = satelliteOf(self)) {
                    requestSatelliteLink(*source, link.home, seat);
                }
            },
            ((taken >> static_cast<unsigned>(seat)) & 1U) != 0));
    }
}
