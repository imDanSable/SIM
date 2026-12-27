#include "Mft.hpp"

#include <algorithm>
#include <bit>

Mft::Mft() : Main(NodeIdentity::Mft)
{
    config(PARAMS_LEN, 0, 0, 0);
    for (int bank = 0; bank < kBanks; ++bank)
        helper::RadioSwitches::configure(*configSwitch(PARAM_BANK + bank, 0.F, 1.F, 0.F,
                                                       "Select bank " + std::to_string(bank + 1),
                                                       {"Off", "On"}));
    output_.setChannel(-1);
}

void Mft::onAdd(const AddEvent& event)
{
    Connectable::onAdd(event);
    if (restore_ && restore_->owner != id) restore_.emplace(Restore{});
}

void Mft::Input::onMessage(const rack::midi::Message& message)
{
    const auto& bytes = message.bytes;
    if (bytes.empty()) return;
    if (bytes[0] != 0xf0 &&
        (message.getStatus() != 0xb || bytes.size() != 3 || bytes[1] >= 128 || bytes[2] >= 128))
        return;
    Packet packet{};
    packet.frame = message.frame;
    packet.session = owner.session_.load();
    auto lost = overrun.load();
    if (!packet.session || lost >= packet.session) return;
    packet.revision = edit.load().revision;
    auto end = packets.end.load();
    if (!packets.full() && reserved.compare_exchange_strong(end, end + 1)) {
        packet.bytes[0] = bytes[0];
        if (bytes.size() <= sizeof(packet.bytes)) {
            packet.size = bytes.size();
            std::copy(bytes.begin(), bytes.end(), packet.bytes);
        }
        packets.push(packet);
        return;
    }
    while (lost < packet.session && !overrun.compare_exchange_strong(lost, packet.session)) {}
}

bool Mft::selectBank(int bank)
{
    const auto current = status();
    if (bank < 0 || bank >= current.bankCount) return false;
    choices_.publish({input_.reserved.load(), session_.load(), ++latestChoice_, bank});
    return true;
}

void Mft::receiveConfig(const Packet& reply)
{
    playing_.request = config_.receive({reply.bytes, reply.size});
    if (config_.status() == mft::TwisterConfig::Status::Invalid)
        playing_.state = State::Invalid;
    else if (config_.status() == mft::TwisterConfig::Status::Complete)
        adoptLayout();
    if (!playing_.request.empty() || playing_.state != State::Reading) reports_.publish(playing_);
}

[[gnu::always_inline]] inline void Mft::route(const ProcessArgs& args, Notices notices)
{
    const auto session = session_.load();
    if (notices.structural() && cv_) {
        if (session)
            publishCv();
        else
            resetCv();
    }
    if (!session) return;
    auto& packets = input_.packets;
    const auto start = packets.start.load();
    auto end = packets.end.load();
    if (end != start && sendingBank_.load()) end = start;
    const auto edit = input_.edit.load();
    if (edit.learning) return;
    const auto nextDeadline = [&] { return args.frame + static_cast<int64_t>(args.sampleRate); };
    const bool lost = input_.overrun.load() == session;
    if (session != playing_.session || (lost && playing_.state != State::Invalid)) {
        resetCv();
        active_ = held_ = refresh_ = 0;
        feedback_ = {};
        playing_ = {};
        playing_.session = session;
        if (lost) {
            packets.clear();
            playing_.state = State::Invalid;
        }
        else {
            playing_.state = State::Reading;
            playing_.request = config_.start();
            replyDeadline_ = nextDeadline();
        }
        reports_.publish(playing_);
    }
    if (lost) return;

    if (revision_ != edit.revision) {
        revision_ = edit.revision;
        if (playing_.bank >= 0) {
            routeBank(false);
            reports_.publish(playing_);
        }
    }

    choices_.take();
    const auto& choice = choices_.value();
    if (playing_.bankCommand >= 0 && sentChoice_.load() == playing_.choiceId()) {
        activate(playing_.bankCommand, false);
    }
    bool pendingChoice = choice.session == session && choice.revision != playing_.choiceRevision;
    int count = 0;
    bool pressed = false;
    Motion motion;
    const auto mapped = edit.slots();
    auto next = start;
    while (next != end || pendingChoice) {
        if (pendingChoice && choice.afterMidi <= next) {
            pendingChoice = false;
            playing_.choiceRevision = choice.revision;
            playing_.bankPress = -1;
            playing_.bankCommand =
                playing_.bank < 0 || choice.bank == playing_.bank ? -1 : choice.bank;
            reports_.publish(playing_);
        }
        if (next == end) break;
        const auto& message = packets.data[next % std::size(packets.data)];
        if (message.session == session && message.frame > args.frame) break;
        ++next;
        if (message.session != playing_.session) continue;
        if (playing_.state == State::Reading) {
            if (message.bytes[0] != 0xf0) continue;
            replyDeadline_ = nextDeadline();
            receiveConfig(message);
            continue;
        }
        if (message.bytes[0] == 0xb0 + playing_.systemChannel &&
            activate(message.bytes[1], true, message.bytes[2]))
            continue;
        if (playing_.bank < 0) continue;
        auto slots = mapped;
        if (cv_) {
            if (message.bytes[0] == 0xf0) continue;
            slots = cv_->slotsByNumber[message.bytes[1]];
        }
        for (; slots; slots &= slots - 1) {
            const int i = std::countr_zero(slots);
            auto& route = playing_.routes[i];
            if (message.bytes[0] != 0xb0 + route.address.channel ||
                message.bytes[1] != route.address.number)
                continue;
            const auto value = message.bytes[2];
            if (isPress(i) && value != 0 && value != 127) continue;
            if (cv_) {
                if (playable(route.hardware)) setCv(i, value);
                if (!(mapped & (1ULL << i))) continue;
            }
            if (!playable(route.state) || !route.revision) {
                if (isPress(i)) continue;
                const int position = i % kPositions;
                const auto& knob = config_.layout()->controls[playing_.bank][position];
                if (knob.encoderType != mft::kAbsoluteCc ||
                    (i >= kPositions && !knob.isShiftSwitch()))
                    continue;
                const auto sources =
                    playable(route.state) ? 1U << position : turnSources(route.address);
                if (sources != 0 && (sources & (sources - 1)) == 0)
                    motion.known |= sources;
                else
                    motion.possible |= sources & edit.turnPositions;
                break;
            }
            if (message.revision < route.revision) break;
            if (isPress(i)) {
                if (!writePress(i, value)) break;
                pressed = true;
            }
            else {
                auto& slot = slots_[playing_.bank][i];
                slot.cc = value;
                slot.lastTurn = count;
                touched_[count++] = {static_cast<uint8_t>(playing_.bank), static_cast<uint8_t>(i)};
                refresh_ &= ~(1ULL << i);
            }
            ++route.played;
            break;
        }
    }

    if (playing_.state == State::Reading && args.frame >= replyDeadline_) {
        config_.timeout();
        playing_.state = State::TimedOut;
        playing_.request = {};
        reports_.publish(playing_);
    }
    if (active_ || playing_.moving || count || motion.known || motion.possible)
        play(args, session, count, motion);
    if (pressed) reports_.publish(playing_);
    if (next != start) packets.start.store(next);
}

template class Main<Mft>;
