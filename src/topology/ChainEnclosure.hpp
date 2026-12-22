#pragma once

#include <cstdint>

extern "C" {
struct NVGcontext;
}

namespace enclosure {

inline constexpr float kBorderWidth = 1.0F;
inline constexpr float kSeamOverlap = 0.3F;

enum class PaintKind : std::uint8_t { Outline, SeamMask };

struct Rect {
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;

    friend constexpr bool operator==(const Rect&, const Rect&) = default;
};

struct Paint {
    PaintKind kind = PaintKind::Outline;
    Rect rect{};

    friend constexpr bool operator==(const Paint&, const Paint&) = default;
};

struct ModulePaint {
    Paint items[4]{};
    int count = 0;
};

struct EdgeFlags {
    bool active = false;
    bool top = false;
    bool bottom = false;
    bool leftOutline = false;
    bool rightOutline = false;
    bool leftSeam = false;
    bool rightSeam = false;

    friend constexpr bool operator==(const EdgeFlags&, const EdgeFlags&) = default;
};

[[nodiscard]] constexpr EdgeFlags edgeFlags(bool connectedLeft, bool connectedRight) noexcept
{
    EdgeFlags flags;
    if (!connectedLeft && !connectedRight) { return flags; }
    flags.active = true;
    flags.top = true;
    flags.bottom = true;
    flags.leftOutline = !connectedLeft;
    flags.rightOutline = !connectedRight;
    flags.leftSeam = connectedLeft;
    flags.rightSeam = connectedRight;
    return flags;
}

[[nodiscard]] constexpr ModulePaint modulePaint(float width,
                                                float height,
                                                bool connectedLeft,
                                                bool connectedRight) noexcept
{
    ModulePaint paint;
    const EdgeFlags flags = edgeFlags(connectedLeft, connectedRight);
    if (!flags.active) { return paint; }

    const float sideHeight = height - (2.0F * kBorderWidth);
    const float seamWidth = kBorderWidth + kSeamOverlap;
    if (flags.leftSeam) {
        paint.items[paint.count++] =
            Paint{PaintKind::SeamMask, Rect{0.0F, kBorderWidth, seamWidth, sideHeight}};
    }
    if (flags.rightSeam) {
        paint.items[paint.count++] = Paint{
            PaintKind::SeamMask, Rect{width - kBorderWidth, kBorderWidth, seamWidth, sideHeight}};
    }
    paint.items[paint.count++] = Paint{PaintKind::Outline, Rect{0.0F, 0.0F, width, kBorderWidth}};
    paint.items[paint.count++] =
        Paint{PaintKind::Outline, Rect{0.0F, height - kBorderWidth, width, kBorderWidth}};
    if (flags.leftOutline) {
        paint.items[paint.count++] =
            Paint{PaintKind::Outline, Rect{0.0F, kBorderWidth, kBorderWidth, sideHeight}};
    }
    if (flags.rightOutline) {
        paint.items[paint.count++] = Paint{
            PaintKind::Outline, Rect{width - kBorderWidth, kBorderWidth, kBorderWidth, sideHeight}};
    }
    return paint;
}

void drawChainEnclosure(NVGcontext* vg,
                        float width,
                        float height,
                        bool connectedLeft,
                        bool connectedRight);

}  // namespace enclosure
