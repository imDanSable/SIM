#include "MftSatellite.hpp"

void Mft::onMembersChange()
{
    if (satellites().empty()) { cv_.reset(); }
    else if (!cv_) {
        cv_.emplace();
        if (playing_.bank >= 0) { enterCvBank(); }
    }
}

void Mft::onBypass(const BypassEvent& event)
{
    Connectable::onBypass(event);
    for (auto* satellite : satellites()) {
        for (auto& output : satellite->outputs) {
            output.setChannels(0);
        }
    }
}

void Mft::enterCvBank()
{
    if (cv_->bank == playing_.bank) { return; }
    if (cv_->bank >= 0) {
        const auto& controls = config_.layout()->controls[cv_->bank];
        for (int i = 0; i < kPositions; ++i) {
            if (controls[i].switchAction == mft::SwitchAction::CcHold &&
                cv_->volts[cv_->bank][kTurns + i] != 0.F) {
                setCv(kTurns + i, 0);
            }
        }
    }
    cv_->bank = playing_.bank;
    cv_->slotsByNumber.fill(0);
    for (int i = 0; i < kSlots; ++i) {
        cv_->slotsByNumber[playing_.routes[i].address.number] |= 1ULL << i;
    }
}

void Mft::setCv(int index, uint8_t cc)
{
    const int bank = cv_->bank;
    const int position = index % kPositions;
    const bool bipolar = !isPress(index) && config_.layout()->controls[bank][position].hasDetent;
    const float volts = bipolar ? (cc - (cc < 64 ? 63 : 64)) * (5.F / 63.F) : cc * (10.F / 127.F);
    auto& previous = cv_->volts[bank][index];
    if (previous == volts) { return; }
    previous = volts;
    for (auto* member : satellites()) {
        auto& satellite = *static_cast<MftSatellite*>(member);
        if (satellite.gesture != gestureOf(index) || satellite.isBypassed()) { continue; }
        const bool poly = satellite.poly();
        if (!poly && satellite.bank != bank) { continue; }
        auto& output = satellite.outputs[poly ? bank : position];
        if (output.isConnected()) { output.setVoltage(volts, poly ? position : 0); }
    }
}

void Mft::resetCv()
{
    if (!cv_) { return; }
    if (cv_->bank >= 0) { cv_.emplace(); }
    publishCv();
}

void Mft::publishCv()
{
    for (auto* member : satellites()) {
        auto& satellite = *static_cast<MftSatellite*>(member);
        if (satellite.isBypassed()) { continue; }
        const bool poly = satellite.poly();
        for (int port = 0; port < satellite.getNumOutputs(); ++port) {
            auto& output = satellite.outputs[port];
            if (!output.isConnected()) { continue; }
            output.setChannels(poly ? kPositions : 1);
            const auto& bank = cv_->volts[poly ? port : satellite.bank];
            output.writeVoltages(&bank[slotIndex(poly ? 0 : port, satellite.gesture)]);
        }
    }
}
