#pragma once

#include "../plugin.hpp"
#include "../topology/Composition.hpp"
#include "Walk.hpp"

#include <span>

constexpr int kPolyDomain = 16;

class EndpointObservation final {
   public:
    [[nodiscard]] static int baseLength(Module& main, int sourceInput, bool connected) noexcept
    {
        if (!connected) { return 0; }
        return main.inputs[sourceInput].getChannels();
    }

    static void inXMode(topology::LayoutFacts& facts, const LeftBinding::Chain& members) noexcept
    {
        if (members.inx != nullptr) { facts.inX.mode = members.inx->mode(); }
    }

    static void inXWidths(std::array<int, topology::kMaxInXPorts>& widths,
                          const LeftBinding::Chain& members) noexcept
    {
        if (members.inx != nullptr) { members.inx->portChannels(widths); }
    }

    [[nodiscard]] static topology::InXMode inXMode(const LeftBinding::Chain& members) noexcept
    { return members.inx->mode(); }

    [[nodiscard]] static float inXVoltage(const LeftBinding::Chain& members,
                                          int port,
                                          int channel) noexcept
    { return members.inx->inputs[InX::INPUTS + port].getVoltage(channel); }

    static void rexWindows(std::span<topology::ReXWindow> windows,
                           const LeftBinding::Chain& members,
                           int voice,
                           bool panelDue,
                           int domain) noexcept
    {
        for (int slot = 0; slot < topology::kMaxReX; ++slot) {
            const auto index = static_cast<std::size_t>(slot);
            auto* rex = members.rex[index];
            if (rex == nullptr) { continue; }
            const auto controls = rex->acquireControls(voice, panelDue);
            windows[index] = topology::rexWindow(domain, controls.start, controls.length,
                                                 rex->nudges_[ReX::PARAM_START],
                                                 rex->nudges_[ReX::PARAM_LENGTH]);
        }
    }

    static void rexPanelWindows(std::span<topology::ReXWindow> windows,
                                const LeftBinding::Chain& members,
                                int domain,
                                bool cache = true) noexcept
    {
        for (int slot = 0; slot < topology::kMaxReX; ++slot) {
            const auto index = static_cast<std::size_t>(slot);
            auto* rex = members.rex[index];
            if (rex == nullptr) { continue; }
            rex->initializeConnectionState();
            const auto knob = [rex](int paramId) { return rex->readKnob(paramId); };
            const auto& nudges = rex->nudges_;
            if (!rex->startConnected_) {
                const auto start = knob(ReX::PARAM_START);
                if (cache) {
                    rex->panelStart_ = start;
                    rex->panelStartValid_ = true;
                }
                windows[index].start =
                    topology::rexGate(domain, start, 0, nudges[ReX::PARAM_START]);
            }
            if (!rex->lengthConnected_) {
                const auto length = knob(ReX::PARAM_LENGTH);
                if (cache) {
                    rex->panelLength_ = length;
                    rex->panelLengthValid_ = true;
                }
                windows[index].width =
                    topology::rexGate(domain, length, 1, nudges[ReX::PARAM_LENGTH]);
            }
        }
    }

    [[nodiscard]] static bool tickReXKnobs(const LeftBinding::Chain& members, int domain) noexcept
    {
        bool moved = false;
        for (auto* rex : members.rex) {
            if (rex == nullptr) { continue; }
            const auto take = [rex, domain, &moved](int paramId, float& cached, bool& valid) {
                const auto read = rex->readKnob(paramId);
                moved = moved || topology::rexGate(domain, read, 0, 0) !=
                                     topology::rexGate(domain, cached, 0, 0);
                cached = read;
                valid = true;
            };
            if (!rex->startConnected_) {
                take(ReX::PARAM_START, rex->panelStart_, rex->panelStartValid_);
            }
            if (!rex->lengthConnected_) {
                take(ReX::PARAM_LENGTH, rex->panelLength_, rex->panelLengthValid_);
            }
        }
        return moved;
    }

    static void rexFacts(topology::LayoutFacts& facts,
                         const LeftBinding::Chain& members,
                         int voice,
                         bool panelDue,
                         int domain) noexcept
    { rexWindows(facts.rex, members, voice, panelDue, domain); }

    [[nodiscard]] static bool reXTriggerPatched(const LeftBinding::Chain& members) noexcept
    {
        for (const auto* rex : members.rex) {
            if (rex != nullptr && rex->triggerJacks_ != 0) { return true; }
        }
        return false;
    }

    [[nodiscard]] static bool readReXTriggers(const LeftBinding::Chain& members) noexcept
    {
        bool counted = false;
        for (auto* rex : members.rex) {
            if (rex != nullptr) { counted |= rex->readTriggers(); }
        }
        return counted;
    }

    [[nodiscard]] static bool reXCvConnected(const LeftBinding::Chain& members) noexcept
    {
        for (auto* rex : members.rex) {
            if (rex == nullptr) { continue; }
            if (!rex->startConnectionKnown_ || !rex->lengthConnectionKnown_) {
                rex->initializeConnectionState();
            }
            if (rex->startConnected_ || rex->lengthConnected_) { return true; }
        }
        return false;
    }

    static void addRecipeSources(topology::RuntimeValues& values,
                                 const topology::ValueRecipe& recipe,
                                 Module& main,
                                 int sourceInput,
                                 const LeftBinding::Chain& members,
                                 const topology::LayoutFacts& facts) noexcept
    {
        addSource(values, recipe.primary, main, sourceInput, members, facts);
        if (recipe.combine) {
            addSource(values, recipe.secondary, main, sourceInput, members, facts);
        }
    }

    static void addSource(topology::RuntimeValues& values,
                          const topology::SourceAddress& address,
                          Module& main,
                          int sourceInput,
                          const LeftBinding::Chain& members,
                          const topology::LayoutFacts& facts) noexcept
    {
        if (address.kind == topology::SourceKind::Base) {
            if (values.base.empty() && facts.baseLength > 0) {
                values.base = std::span(main.inputs[sourceInput].getVoltages(),
                                        static_cast<std::size_t>(facts.baseLength));
            }
            return;
        }
        if (address.kind != topology::SourceKind::Port || members.inx == nullptr ||
            address.index < 0 || address.index >= topology::kMaxInXPorts) {
            return;
        }

        const auto port = static_cast<std::size_t>(address.index);
        const int width = facts.inX.widths[port];
        if (values.inX[port].empty() && width > 0 && members.inx->connected_[port]) {
            values.inX[port] =
                std::span(members.inx->inputs[InX::INPUTS + address.index].getVoltages(),
                          static_cast<std::size_t>(width));
        }
    }
};
