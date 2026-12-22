#include "ChainModuleWidget.hpp"

#include "../theme/Palette.hpp"
#include "ChainCorner.hpp"
#include "ChainEnclosure.hpp"
#include "ChainMenu.hpp"
#include "Connectable.hpp"
#include "SatelliteMenu.hpp"

struct ChainEnclosureLayer : rack::widget::Widget {
    std::array<bool, 2> connected{};

    void draw(const DrawArgs& args) override
    { enclosure::drawChainEnclosure(args.vg, box.size.x, box.size.y, connected[0], connected[1]); }
};

struct ChainCorner : rack::widget::Widget {
    rack::app::ModuleWidget* source;
    ChainSide side;
    rack::app::LightWidget* light = new rack::app::LightWidget;

    ChainCorner(rack::app::ModuleWidget* source, ChainSide side) : source(source), side(side)
    {
        light->box.size = {chain_ui::kCornerLightSize, chain_ui::kCornerLightSize};
        addChild(light);
    }

    void onButton(const ButtonEvent& event) override
    {
        Widget::onButton(event);
        if (event.button == GLFW_MOUSE_BUTTON_LEFT && event.action == GLFW_PRESS &&
            (event.mods & RACK_MOD_MASK) == 0 && openChainAddMenu(source, side)) {
            event.consume(this);
        }
    }
};

ChainModuleWidget::ChainModuleWidget(std::string panelName, rack::engine::Module* module)
    : ThemedModuleWidget(std::move(panelName))
{
    setModule(module);

    enclosure_ = new ChainEnclosureLayer;
    addChild(enclosure_);
    for (const auto side : {ChainSide::Left, ChainSide::Right}) {
        auto* corner = new ChainCorner(this, side);
        corners_[static_cast<std::size_t>(side)] = corner;
        addChild(corner);
    }
    onResize({});
}

void ChainModuleWidget::onResize(const ResizeEvent&)
{
    enclosure_->box.size = box.size;
    const auto ring = chain_ui::cornerRing(currentTheme());
    for (auto* corner : corners_) {
        const auto place = chain_ui::corner(corner->side, box.size.x);
        corner->box = {{place.x, 0.0F}, {place.width, chain_ui::kCornerHeight}};
        corner->light->box.pos = {place.lightX, place.lightY};
        corner->light->bgColor = palette::rgb(ring.color, ring.alpha);
    }
}

void ChainModuleWidget::refreshPanel()
{
    ThemedModuleWidget::refreshPanel();
    onResize({});
}

void ChainModuleWidget::step()
{
    if (const auto* connectable = dynamic_cast<const Connectable*>(module)) {
        if (connectable->takeUiConnections(enclosure_->connected)) {
            for (std::size_t side = 0; side < corners_.size(); ++side) {
                const auto light = chain_ui::cornerLight(enclosure_->connected[side]);
                corners_[side]->light->color = palette::rgb(light.color, light.alpha);
            }
        }
    }
    ThemedModuleWidget::step();
    if (defaultChainWait_.due()) { serviceDefaultChainInsertion(this); }
}

void ChainModuleWidget::appendContextMenu(rack::ui::Menu* menu)
{
    ThemedModuleWidget::appendContextMenu(menu);
    auto* connectable = dynamic_cast<Connectable*>(module);
    if (connectable != nullptr && isHome(connectable->identity())) { appendHomeLabel(menu, *this); }
    appendChainContextMenu(menu, connectable);
}
