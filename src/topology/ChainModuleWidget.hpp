#pragma once

#include <array>
#include <string>

#include "../theme/ThemedModuleWidget.hpp"
#include "ChainMenu.hpp"

struct ChainCorner;
struct ChainEnclosureLayer;

struct ChainModuleWidget : ThemedModuleWidget {
    explicit ChainModuleWidget(std::string panelName, rack::engine::Module* module);

    void step() override;
    void appendContextMenu(rack::ui::Menu* menu) override;
    void onResize(const ResizeEvent& event) override;

   protected:
    void refreshPanel() override;

   private:
    ChainEnclosureLayer* enclosure_ = nullptr;
    std::array<ChainCorner*, 2> corners_{};
    DefaultChainWait defaultChainWait_;
};
