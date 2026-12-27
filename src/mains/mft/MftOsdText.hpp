#pragma once

#include "DisplayReading.hpp"
#include "MftPanel.hpp"

#include <functional>

namespace mft {

struct OsdText {
    using Gesture = Mft::Gesture;

    static constexpr float kMinText = 6.F;

    static constexpr float kLineHeight = 1.12F;
    static constexpr float kBlockGap = 0.12F;
    static constexpr float kBarPad = 0.24F;
    static constexpr float kGlyphWidth = 1.1F;
    static constexpr float kSpace = 0.28F;
    static constexpr float kBarSpace = 0.5F;

    static constexpr auto kDot = " · ";

    struct Block {
        Gesture gesture{};
        std::string module, label, unit;
        std::optional<Glyph> glyph;
        bool value{};
        bool bar{};
        bool warning{};

        bool operator==(const Block&) const = default;
        float valueGap() const
        { return bar ? kBarSpace : kSpace; }
    };
    using Blocks = std::vector<Block>;

    struct Line {
        std::string text;
        float name{};
        float slot{};
    };

    const Mft::Display& display;
    std::function<float(const std::string&, float em)> width;
    rack::math::Vec room;
    float size{};

    std::string caps(const std::string& text) const
    { return display.caps ? upperCase(text) : text; }

    std::string sample() const
    {
        const int limit = display.lengths[2];
        return "−" + std::string((limit ? limit : Mft::Display::kMaxLength) - 1, '0');
    }

    Blocks blocks(const Cell& cell) const
    {
        const auto& turn = cell[Gesture::Turn];
        Blocks result;
        for (const auto gesture : {Gesture::Turn, Gesture::Press, Gesture::Shifted}) {
            const auto& reading = cell[gesture];
            if (!reading) continue;
            auto& block = result.emplace_back();
            block.gesture = gesture;
            const bool repeated = gesture != Gesture::Turn && turn && !reading->label.empty() &&
                                  reading->module == turn->module;
            if (!repeated)
                block.module = displayField(reading->module, display.caps, display.lengths[0]);
            block.label = displayField(reading->label, display.caps, display.lengths[1]);
            block.unit = displayUnit(reading->unit, display.caps, display.lengths[3]);
            block.glyph = reading->glyph;
            block.value = !reading->value.empty() || !reading->unit.empty();
            block.bar = reading->bar.has_value();
            if (reading->warning) {
                auto& warning = result.emplace_back();
                warning.label = caps(reading->warning);
                warning.warning = true;
            }
        }
        return result;
    }

    std::vector<Line> wrap(const Block& block) const
    {
        std::vector<Line> lines(1);
        if (block.glyph) lines[0].name = size * kGlyphWidth;
        const auto add = [&](const std::string& name, const char* gap) {
            for (size_t start = 0; start < name.size();) {
                const auto end = std::min(name.find(' ', start), name.size());
                const auto word = name.substr(start, end - start);
                auto& line = lines.back();
                const auto text = line.text.empty() ? word : line.text + gap + word;
                const bool symbol = block.glyph && lines.size() == 1;
                const float wide = width(text, size) + (symbol ? size * (kGlyphWidth + kSpace) : 0);
                if (wide > room.x && !line.text.empty())
                    lines.push_back({word, width(word, size)});
                else
                    line = {text, wide};
                gap = " ";
                start = end + 1;
            }
        };
        add(block.module, "");
        const float label = width(block.label, size);
        if (lines.back().name + width(kDot, size) + label > room.x && label <= room.x &&
            !block.module.empty())
            lines.emplace_back();
        add(block.label, kDot);
        if (block.value) {
            const float slot = width(sample() + block.unit, size);
            const float name = lines.back().name;
            const bool below = block.bar ? lines.size() > 1 : block.gesture == Gesture::Turn;
            if (name > 0 && (below || name + size * block.valueGap() + slot > room.x))
                lines.emplace_back();
            lines.back().slot = slot;
        }
        else if (lines[0].name <= 0)
            lines.clear();
        return lines;
    }

    float height(const Block& block, size_t lines) const
    {
        if (!block.bar) return size * kLineHeight * lines;
        return size * (kLineHeight * std::max<size_t>(lines, 1) + kBarPad);
    }

    bool fits(const Blocks& blocks) const
    {
        float left = room.y + size * kBlockGap;
        for (const auto& block : blocks) {
            const auto lines = wrap(block);
            for (const auto& line : lines)
                if (std::max(line.name, line.slot) > room.x) return false;
            left -= height(block, lines.size()) + size * kBlockGap;
        }
        return left >= 0;
    }

    void fit(const std::vector<Blocks>& cells, bool row)
    {
        float low = kMinText;
        for (float high = room.y / (row ? 3.5F : 1.F); high - low > 0.5F;) {
            size = (low + high) / 2;
            const bool fit = std::all_of(cells.begin(), cells.end(),
                                         [this](const Blocks& blocks) { return fits(blocks); });
            (fit ? low : high) = size;
        }
        size = low;
    }
};

}  // namespace mft
