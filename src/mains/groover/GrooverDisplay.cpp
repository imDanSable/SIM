#include "GrooverDisplay.hpp"

#include <algorithm>
#include <array>

namespace groover {
void advanceTurn(PageTurn& turn, const PageCaches& caches)
{
    auto* incoming = caches[static_cast<std::size_t>(turn.front)];
    turn.advance(static_cast<float>(APP->window->getLastFrameDuration()),
                 rack::settings::frameRateLimit,
                 !incoming->dirty && incoming->getImageHandle() >= 0);
}

void drawTurn(const rack::widget::Widget::DrawArgs& args,
              const PageTurn& turn,
              const PageCaches& caches)
{
    const auto draw = [&](int cacheIndex, float alpha) {
        if (turn.pages[static_cast<std::size_t>(cacheIndex)] < 0) { return; }
        nvgSave(args.vg);
        nvgGlobalAlpha(args.vg, alpha);
        caches[static_cast<std::size_t>(cacheIndex)]->draw(args);
        nvgRestore(args.vg);
    };
    if (turn.mix < 1.0F) { draw(1 - turn.front, 1.0F - turn.mix); }
    draw(turn.front, turn.mix);
}

std::array<char, 4> utf8(unsigned codePoint)
{
    return {static_cast<char>(0xE0U | codePoint >> 12U),
            static_cast<char>(0x80U | (codePoint >> 6U & 0x3FU)),
            static_cast<char>(0x80U | (codePoint & 0x3FU)), '\0'};
}

void drawDigits(NVGcontext* vg, unsigned zero, int value, float x, float y)
{
    std::array<char, 8> text{};
    const auto put = [&text](int at, unsigned codePoint) {
        const auto bytes = utf8(codePoint);
        std::copy_n(bytes.begin(), 3, text.begin() + at);
    };
    if (value >= 10) {
        put(0, zero + static_cast<unsigned>(value / 10));
        put(3, zero + static_cast<unsigned>(value % 10));
    }
    else {
        put(0, zero + static_cast<unsigned>(value));
    }
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    const float width = nvgTextBounds(vg, 0.0F, 0.0F, text.data(), nullptr, nullptr);
    nvgText(vg, x - 0.5F * width, y, text.data(), nullptr);
}

}  // namespace groover
