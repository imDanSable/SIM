#include "ChainEnclosure.hpp"

#include <rack.hpp>

#include "../theme/Palette.hpp"
#include "../theme/Theme.hpp"

namespace enclosure {

void drawChainEnclosure(NVGcontext* vg,
                        float width,
                        float height,
                        bool connectedLeft,
                        bool connectedRight)
{
    if (vg == nullptr) { return; }
    const ModulePaint paint = modulePaint(width, height, connectedLeft, connectedRight);
    if (paint.count == 0) { return; }

    const ThemeId theme = currentTheme();
    const NVGcolor panel = palette::rgb(palette::panelBackground.forTheme(theme));
    const NVGcolor accent = palette::rgb(palette::chainOutline.forTheme(theme));
    for (int i = 0; i < paint.count; ++i) {
        const Paint& item = paint.items[i];
        const NVGcolor color = item.kind == PaintKind::SeamMask ? panel : accent;
        nvgBeginPath(vg);
        nvgRect(vg, item.rect.x, item.rect.y, item.rect.width, item.rect.height);
        nvgFillColor(vg, color);
        nvgFill(vg);
    }
}

}  // namespace enclosure
