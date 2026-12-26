#include "plugin.hpp"
#include "helpers/ControlRate.hpp"
#include "mains/groover/Groover.hpp"
#include "mains/groover/Tooltips.hpp"
#include "mains/mft/Mft.hpp"
#include "theme/Theme.hpp"
#include "topology/ChainDefaults.hpp"

#include <optional>
#include <span>
#include <string>
#include <vector>

Plugin* pluginInstance;

namespace {

std::string identitiesToString(std::span<const NodeIdentity> identities)
{
    std::string result;
    result.reserve(identities.size());
    for (const NodeIdentity identity : identities) {
        result.push_back(static_cast<char>(identity));
    }
    return result;
}

std::optional<std::vector<NodeIdentity>> parseIdentities(const json_t* value)
{
    if (value == nullptr || json_is_string(value) == 0) { return std::nullopt; }
    const char* text = json_string_value(value);
    if (text == nullptr) { return std::nullopt; }

    std::vector<NodeIdentity> result;
    for (const char* cursor = text; *cursor != '\0'; ++cursor) {
        result.push_back(static_cast<NodeIdentity>(*cursor));
    }
    return result;
}

std::optional<std::vector<NodeIdentity>> parseSide(const json_t* chainJ, const char* key)
{
    const json_t* value = json_object_get(chainJ, key);
    if (value == nullptr) { return std::vector<NodeIdentity>{}; }
    return parseIdentities(value);
}

void writeChainDefaults(json_t* rootJ)
{
    if (rootJ == nullptr || json_is_object(rootJ) == 0) { return; }

    json_t* defaultsJ = json_object();
    for (const StoredChainDefault& row : saveChainDefaults()) {
        json_t* chainJ = json_object();
        const std::string left = identitiesToString(row.chain.left);
        const std::string right = identitiesToString(row.chain.right);
        json_object_set_new(chainJ, "left", json_string(left.c_str()));
        json_object_set_new(chainJ, "right", json_string(right.c_str()));
        const std::string key(1, static_cast<char>(row.mainModule));
        json_object_set_new(defaultsJ, key.c_str(), chainJ);
    }
    json_object_set_new(rootJ, "chainDefaults", defaultsJ);
}

void readChainDefaults(json_t* rootJ)
{
    json_t* defaultsJ = rootJ != nullptr ? json_object_get(rootJ, "chainDefaults") : nullptr;
    if (defaultsJ == nullptr || json_is_object(defaultsJ) == 0) {
        loadChainDefaults({});
        return;
    }

    std::vector<StoredChainDefault> rows;
    const char* key = nullptr;
    json_t* chainJ = nullptr;
    json_object_foreach(defaultsJ, key, chainJ)
    {
        if (key == nullptr || key[0] == '\0' || key[1] != '\0' || json_is_object(chainJ) == 0) {
            continue;
        }
        const auto left = parseSide(chainJ, "left");
        const auto right = parseSide(chainJ, "right");
        if (!left || !right) { continue; }
        rows.push_back(
            StoredChainDefault{static_cast<NodeIdentity>(key[0]), ChainDefault{*left, *right}});
    }
    loadChainDefaults(rows);
}

}  // namespace

extern "C" json_t* settingsToJson()
{
    json_t* rootJ = themeSettingsToJson();
    if (rootJ == nullptr) { rootJ = json_object(); }
    writeChainDefaults(rootJ);
    json_object_set_new(rootJ, "controlRate", json_integer(controlPeriod()));
    json_object_set_new(rootJ, "hideHints", json_boolean(hideHints));
    json_object_set_new(rootJ, "grooverFlapOpen", json_boolean(Groover::flapOpenByDefault));
    json_object_set_new(rootJ, "grooverPickerOpen", json_boolean(Groover::pickerOpenByDefault));
    json_object_set_new(rootJ, "mftDisplay", Mft::defaultDisplay.toJson());
    return rootJ;
}

extern "C" void settingsFromJson(json_t* rootJ)
{
    themeSettingsFromJson(rootJ);
    Mft::defaultDisplay = Mft::Display::fromJson(json_object_get(rootJ, "mftDisplay"));
    readChainDefaults(rootJ);
    const json_t* period = rootJ != nullptr ? json_object_get(rootJ, "controlRate") : nullptr;
    setControlPeriod(json_is_integer(period) ? static_cast<unsigned>(json_integer_value(period))
                                             : kDefaultControlPeriod);
    hideHints = json_is_true(json_object_get(rootJ, "hideHints"));
    Groover::flapOpenByDefault = json_is_true(json_object_get(rootJ, "grooverFlapOpen"));
    Groover::pickerOpenByDefault = json_is_true(json_object_get(rootJ, "grooverPickerOpen"));
}

void init(Plugin* p)
{
    pluginInstance = p;
    p->addModel(modelReX);
    p->addModel(modelInX);
    p->addModel(modelVia);
    p->addModel(modelPhi);
    p->addModel(modelModX);
    p->addModel(modelGaitX);
    p->addModel(modelOutX);
    p->addModel(modelArr);
    p->addModel(modelBank);
    p->addModel(modelSpike);
    p->addModel(modelGmod);
    p->addModel(modelTie);
    p->addModel(modelCoerce);
    p->addModel(modelCoerce6);
    p->addModel(modelMem);
    p->addModel(modelMft);
    p->addModel(modelMftBank);
    p->addModel(modelMftPoly);
    p->addModel(modelSnap);
    p->addModel(modelVary);
    p->addModel(modelPolytail);
    p->addModel(modelSpreader);
    p->addModel(modelBlank);
    p->addModel(modelGroover);
    p->addModel(modelSubX);
    p->addModel(modelGrooverChoke);
    p->addModel(modelGrooverChannel);
}
