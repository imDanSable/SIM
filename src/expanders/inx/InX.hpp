#pragma once

#include "../../topology/Composition.hpp"
#include "../../topology/Connectable.hpp"

class EndpointObservation;

struct InX : Connectable {
    static constexpr NodeIdentity kNodeIdentity = NodeIdentity::InX;
    enum ParamId { PARAM_MODE, PARAMS_LEN };
    enum InputId { INPUTS = 0, INPUTS_LEN = topology::kMaxInXPorts };
    enum OutputId { OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    InX();
    void onPortChange(const PortChangeEvent& event) override;
    void process(const ProcessArgs& args) override
    {
        (void)args;
        if (widthCheckIn_ > 0 && --widthCheckIn_ == 0) { checkWidths(); }
    }

    static constexpr int kWidthCheckPeriod = 4096;
    static constexpr int kWidthCheckAfterPortChange = 2;

   private:
    [[nodiscard]] topology::InXMode mode();
    void checkWidths() noexcept;
    void portChannels(std::array<int, topology::kMaxInXPorts>& widths);
    void initializeConnectionState() noexcept;

    std::array<bool, topology::kMaxInXPorts> connected_{};
    std::array<bool, topology::kMaxInXPorts> connectionKnown_{};
    bool connectionsInitialized_ = false;
    std::array<int, topology::kMaxInXPorts> seenWidths_{};
    int widthCheckIn_ = 0;

    friend class EndpointObservation;
};
