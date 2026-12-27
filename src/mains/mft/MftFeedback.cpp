#include "MftFeedback.hpp"

#include "Mft.hpp"
#include "TwisterDevices.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

void MftFeedback::startQuiet()
{
    constexpr double kQuietSeconds = 0.15;
    quietRemaining_ = kQuietSeconds;
}

void MftFeedback::elapse(float sampleTime)
{
    if (quietRemaining_ > 0.0) {
        quietRemaining_ -= sampleTime;
        if (quietRemaining_ <= 0.5 * sampleTime) quietRemaining_ = 0.0;
    }
}

void MftFeedback::turn(uint8_t cc, const MftAssignment& target, bool shifted)
{
    target.write(cc / 127.F);
    assumedRingCc_[shifted] = cc;
    startQuiet();
}

std::optional<uint8_t> MftFeedback::readRing(const MftAssignment& target, bool shifted)
{
    std::optional<uint8_t> cc;
    if (const auto value = target.read())
        cc = static_cast<uint8_t>(std::lround(std::clamp(*value, 0.F, 1.F) * 127.F));
    if (cc == assumedRingCc_[shifted]) return std::nullopt;
    assumedRingCc_[shifted] = cc;
    return cc;
}

void Mft::play(const ProcessArgs& args, unsigned session, int count, Motion motion)
{
    unsigned moved = motion.known | motion.possible;
    for (auto knobs = moved; knobs; knobs &= knobs - 1)
        feedback_[std::countr_zero(knobs)].startQuiet();
    const auto previous = playing_.quiet;
    playing_.quiet = (playing_.quiet & ~motion.possible) | motion.known;
    bool changed = playing_.quiet != previous || (motion.possible & ~playing_.moving);
    for (int i = 0; i < count; ++i) {
        const auto [bank, index] = touched_[i];
        auto& slot = slots_[bank][index];
        if (slot.lastTurn != i) continue;
        const int position = index % kPositions;
        const bool shifted = gestureOf(index) == Gesture::Shifted;
        auto& feedback = feedback_[position];
        if (session == session_.load()) {
            feedback.turn(slot.cc, slot.assignment, shifted);
            moved |= 1U << position;
            playing_.quiet |= 1U << position;
            if (bank == playing_.bank) {
                playing_.routes[index].feedbackValue.reset();
                changed = true;
            }
            if (bank != playing_.bank || (refresh_ & (1ULL << index))) feedback.forgetRing(shifted);
        }
    }

    const bool poll = active_ && controlsDue();
    uint64_t due = refresh_ | (poll ? active_ : 0U);
    playing_.moving |= moved;
    for (auto waiting = playing_.moving & ~moved; waiting; waiting &= waiting - 1) {
        const int position = std::countr_zero(waiting);
        auto& feedback = feedback_[position];
        feedback.elapse(args.sampleTime);
        if (!feedback.quiet()) {
            playing_.moving &= ~(1U << position);
            playing_.quiet &= ~(1U << position);
            if (playing_.routes[position].feedbackValue ||
                playing_.routes[position + kPositions].feedbackValue)
                changed = true;
            due |= active_ & ((1U << position) | (1U << (position + kPositions)));
        }
    }
    due &= ~uint64_t{playing_.quiet | (playing_.quiet << kPositions)};
    while (due) {
        const int index = std::countr_zero(due);
        const auto bit = 1ULL << index;
        due &= ~bit;
        auto& route = playing_.routes[index];
        std::optional<uint8_t> next;
        if (isPress(index)) {
            const auto value = slots_[playing_.bank][index].assignment.read();
            if (value) next = *value >= 0.5F ? 127 : 0;
            if (next == route.feedbackValue) continue;
        }
        else {
            next = feedback_[index % kPositions].readRing(slots_[playing_.bank][index].assignment,
                                                          gestureOf(index) == Gesture::Shifted);
            if (!next) continue;
        }
        route.feedbackValue = next;
        ++route.update;
        changed = true;
    }
    refresh_ = 0;
    if (changed) reports_.publish(playing_);
}

template <class T>
void Mft::Port<T>::scan()
{
    if (auto* open = this->getDevice()) {
        const auto name = open->getName();
        if (this->getDeviceName(this->getDeviceId()) == name) return;
        setDeviceId(-1);
        pendingSelection = {this->getDriverId(), name};
    }
    if (!pendingSelection.wantsDevice()) return;
    if (this->getDriverId() != pendingSelection.driver) {
        if (!rack::midi::getDriver(pendingSelection.driver)) return;
        restore(pendingSelection);
    }
    std::vector<mft::MidiDevice> devices;
    for (int id : this->getDeviceIds())
        devices.push_back({id, this->getDeviceName(id)});
    const auto match = mft::matchDevice(pendingSelection.device, devices);
    if (match.id < 0) return;
    T::setDeviceId(match.id);
    auto* open = this->getDevice();
    if (open && open->getName() == match.name)
        pendingSelection = {};
    else
        T::setDeviceId(-1);
}

void Mft::scanPorts(double now)
{
    if (now < nextScan_) return;
    nextScan_ = now + 1;
    input_.scan();
    output_.scan();
}

void Mft::readTwister()
{
    if (!input_.getDevice() || !output_.getDevice()) return;
    takeReport();
    latestChoice_ = 0;
    choices_.publish({0, ++nextSession_, latestChoice_, lastBank_});
    session_.store(nextSession_);
}

void Mft::selectPort(rack::midi::Port& port, mft::SavedPort selection)
{
    takeReport();
    if (&port == &input_)
        input_.restore(selection);
    else
        output_.restore(selection);
    nextScan_ = 0;
    service();
}

void Mft::onSave(const SaveEvent&)
{ takeReport(); }

void Mft::takeReport()
{
    const auto session = reports_.value().session;
    if (!reports_.take()) return;
    if (session != reports_.value().session) sent_ = {};
    const auto& report = reports_.value();
    if (report.session == session_.load() && report.bank >= 0) lastBank_ = report.bank;
    pendingReport_ = true;
}

void Mft::watchPlayed(double now)
{
    const auto context = statusContext();
    if (seenVisit_ != context.active.bankVisit) seen_ = {};
    seenVisit_ = context.active.bankVisit;
    const bool timed = osd.mode != Osd::Mode::Off && now - serviced_ <= osd.timeout;
    serviced_ = now;
    for (int i = 0; i < kSlots; ++i) {
        const auto& route = context.report.routes[i];
        auto& seen = seen_[i];
        if (seen.revision != route.revision) seen = {route.revision};
        if (seen.played != route.played) seen = {route.revision, route.played, now + osd.timeout};
        if (!timed) seen.until = -INFINITY;
    }
}

unsigned Mft::played(int position, double now) const
{
    const auto active = statusContext().active;
    if (!active.onBankVisit(seenVisit_)) return 0;
    unsigned gestures = 0;
    for (int i = position; i < kSlots; i += kPositions) {
        const auto& seen = seen_[i];
        const auto binding = slots_[active.bank][i].binding.load();
        const bool leaving = binding.targetBank >= 0 && binding.targetBank != active.bank;
        if (now < seen.until && seen.revision == binding.revision && !leaving)
            gestures |= 1U << static_cast<int>(gestureOf(i));
    }
    return gestures;
}

void Mft::service(double now)
{
    const auto through = input_.packets.start.load();
    takeReport();
    watchPlayed(now);
    if (restore_) {
        lastBank_ = restore_->bank;
        input_.restore(restore_->input);
        output_.restore(restore_->output);
        restoreMappings();
        nextScan_ = now;
    }
    scanPorts(now);
    if (!session_.load()) readTwister();
    const int confirmed = statusContext().active.bank;
    if (bankSwitches_.samplePresses(confirmed, [this](int bank) { selectBank(bank); }))
        bankSwitches_.show(confirmed);
    for (auto mapped = input_.edit.load().slots(); mapped; mapped &= mapped - 1) {
        const int index = std::countr_zero(mapped);
        for (auto banks = banksBySlot_[index]; banks; banks &= banks - 1) {
            const int bank = std::countr_zero(banks);
            if (!slots_[bank][index].assignment.liveHandle()) unassign(index, bank);
        }
    }
    const auto& report = reports_.value();
    if (!pendingReport_ || report.session != session_.load()) return;
    rack::midi::Message message;
    if (!report.request.empty()) {
        message.bytes.assign(report.request.bytes, report.request.bytes + report.request.size);
        output_.sendMessage(message);
    }
    else if (report.bank >= 0 || report.bankCommand >= 0) {
        if (report.choiceRevision != latestChoice_ || input_.overrun.load() == report.session)
            return;
        if (report.bankPress >= 0 && selectBank(report.bankPress)) return;
        message.setStatus(0xb);
        if (report.bankCommand >= 0) {
            if (sentChoice_.load() == report.choiceId()) return;
            message.setChannel(report.systemChannel);
            message.setNote(report.bankCommand);
            message.setValue(127);
            sendingBank_.store(true);
            if (through != input_.reserved.load()) {
                sendingBank_.store(false);
                return;
            }
            output_.sendMessage(message);
            sentChoice_.store(report.choiceId());
            sendingBank_.store(false);
        }
        else {
            for (int i = 0; i < kSlots; ++i) {
                const auto& route = report.routes[i];
                if (!route.feedbackValue) continue;
                const auto knob = isPress(i) ? 0U : 1U << (i % kPositions);
                if (report.quiet & knob) continue;
                const bool moving = report.moving & knob;
                const auto& sent = sent_[i];
                if (route.update == sent.update && (!sent.retry || moving)) continue;
                const auto& slot = slots_[report.bank][i];
                if (route.revision != slot.binding.load().revision) continue;
                message.setChannel(route.address.channel);
                message.setNote(route.address.number);
                message.setValue(*route.feedbackValue);
                if (through != input_.reserved.load() || report.session != session_.load()) return;
                output_.sendMessage(message);
                sent_[i] = {route.update, moving};
            }
        }
    }
    pendingReport_ = false;
}
