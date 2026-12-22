#pragma once

#include <memory>
#include <string>

#include <rack.hpp>

#include "../plugin.hpp"
#include "Theme.hpp"

inline std::shared_ptr<rack::window::Svg> loadPluginSvg(const std::string& pluginRelativePath)
{ return rack::window::Svg::load(rack::asset::plugin(pluginInstance, pluginRelativePath)); }

inline std::shared_ptr<rack::window::Svg> loadThemedComponent(std::string_view name)
{ return loadPluginSvg(componentAsset(name)); }
