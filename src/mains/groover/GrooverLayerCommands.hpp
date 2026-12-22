#pragma once

#include <string_view>

struct Groover;

namespace groover {

void copyLayer(Groover* groover, int layer);
[[nodiscard]] bool hasCopiedLayer();
void pasteLayer(Groover* groover, int layer);
void copyLayerToAll(Groover* groover, int layer);
void initializeLayer(Groover* groover, int layer);
[[nodiscard]] bool applyGrouping(Groover* groover, int layer, std::string_view text);
void clearSwitches(Groover* groover, int first);

}  // namespace groover
