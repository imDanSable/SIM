#pragma once

#include "../../helpers/Latest.hpp"
#include "../../helpers/RadioSwitches.hpp"
#include "../../topology/Connectable.hpp"
#include "MftAssignment.hpp"
#include "MftFeedback.hpp"
#include "TwisterConfig.hpp"

#include <cmath>
#include <string_view>
#include <vector>

namespace mft {

struct Cell;
struct OsdView;
struct Panel;

constexpr std::string_view learnError(MftAssignment::Result result)
{
    using Result = MftAssignment::Result;
    switch (result) {
        case Result::Assigned: return {};
        case Result::Conflict: return "Already mapped";
        case Result::InvalidTarget: return "Need bounded param";
    }
    return {};
}

struct SavedPort {
    json_int_t driver = -1;
    std::string device;
    bool discover{};

    bool wantsDevice() const
    { return discover || !device.empty(); }
};

}  // namespace mft

class Mft : public Main<Mft> {
   public:
    static constexpr int kPositions = mft::TwisterLayout::kPositions;
    static constexpr int kBanks = mft::TwisterLayout::kBanks;
    enum ParamId { PARAM_BANK, PARAMS_LEN = PARAM_BANK + kBanks };
    enum class Gesture { Turn, Shifted, Press };
    static constexpr std::array kGestureLabels{"Turn", "Shift", "Press"};
    enum class State : uint8_t {
        Idle,
        Reading,
        Invalid,
        TimedOut,
        Changed,
        SelectingBank,
        Unsupported,
        UnsupportedPress,
        Toggle,
        ToggleInputOnly,
        Shift,
        BankSelector,
        Ambiguous,
        Ready
    };

    static bool isToggle(State state)
    { return state == State::Toggle || state == State::ToggleInputOnly; }
    static bool playable(State state)
    { return state == State::Ready || isToggle(state); }

    enum class Look : std::uint8_t { Normal, Good, Error, Off };
    static Look readLook(State state)
    { return state == State::Invalid || state == State::TimedOut ? Look::Error : Look::Normal; }

    struct Warning {
        int64_t moduleId;
        int paramId;
        const rack::engine::ParamHandle* owner;
    };

    struct Status {
        State state = State::Idle;
        int bank = -1;
        int bankCount{};
        int assignedBank = -1;
        int64_t moduleId = -1;
        int paramId = -1;
        bool conflict{};
        bool saved{};
        bool missingBanks{};
        uint64_t bankVisit{};
        bool onBankVisit(uint64_t expectedVisit) const
        { return bank >= 0 && (!expectedVisit || bankVisit == expectedVisit); }
        bool canLearn(uint64_t expectedVisit = 0) const
        { return onBankVisit(expectedVisit) && playable(state); }
        bool canClear() const
        { return bank >= 0 && (moduleId >= 0 || conflict); }

        const char* message() const
        {
            if (bank >= 0 && conflict) return "Restore conflict";
            return Mft::statusText(state);
        }

        const char* recovery() const
        {
            if (missingBanks) return "Bank unavailable";
            if (bank < 0 && conflict) return "Restore conflict";
            if (bank < 0 && saved) return "Saved - see menu";
            return "";
        }

        std::string_view rowLabel() const
        {
            if (conflict) return "Conflict";
            if (bank < 0) return saved ? "Saved" : "-";
            if (state == State::Ambiguous) return "Ambig CC";
            if (state == State::BankSelector) return "Bank key";
            if (state == State::Changed) return "Changed";
            if (canLearn()) return "Free";
            if (moduleId < 0) return "Off";
            if (state == State::Shift) return "Shift key";
            return state == State::UnsupportedPress ? "No press" : "No turn";
        }

        bool wouldReplace(int64_t target, int param) const
        { return target != moduleId || param != paramId; }
        int positionAfterLearn(uint64_t expectedVisit,
                               int position,
                               MftAssignment::Result result,
                               int next) const
        {
            if (!canLearn(expectedVisit)) return -1;
            return result == MftAssignment::Result::Assigned ? next : position;
        }
        bool showClearInMenu() const
        { return conflict || assignedBank >= bankCount; }
        Look look() const
        {
            if (conflict || (moduleId >= 0 && !playable(state))) return Look::Error;
            return moduleId >= 0 || (bank < 0 && saved) ? Look::Good : Look::Off;
        }
        bool cannotMap() const
        { return bank >= 0 && !playable(state) && look() == Look::Off; }
    };

    Mft();
    json_t* dataToJson() override;
    void dataFromJson(json_t* data) override;
    void onAdd(const AddEvent& event) override;
    void onSave(const SaveEvent& event) override;

    rack::midi::Input& input()
    { return input_; }
    rack::midi::Output& output()
    { return output_; }
    enum class Advance { Disabled, SkipAssigned, OverwriteAssigned };
    Advance advance = Advance::SkipAssigned;
    struct Display {
        enum class Labels { Both, Module, Parameter };
        enum class Rotation { Numbers, Bars, Both };
        Labels labels = Labels::Both;
        Rotation rotation = Rotation::Numbers;
        bool secondaryLabels = true;
        bool secondaryValues = false;
        bool secondaryGlyphs = true;
        bool units = true;
        bool light = false;
        bool knobColor = false;
        bool topBar = false;
        bool caps = false;
        int decimals = 2;
        static constexpr int kMaxLength = 8;
        static constexpr int kMaxDecimals = 3;
        bool showSecondary() const
        { return secondaryLabels || secondaryValues; }
        bool showGlyphKey() const
        { return showSecondary() && secondaryGlyphs; }
        json_t* lengthsJson() const;
        json_t* toJson() const;
        static Display fromJson(const json_t* options);
        std::array<int, 4> lengths{};
    };
    static Display defaultDisplay;
    Display display = defaultDisplay;
    struct Osd {
        enum class Mode { Off, Row, Pinned, Timed };
        static constexpr std::array kTimeouts{.8, 1.6, 3.};
        Mode mode = Mode::Off;
        float size = 1.F;
        rack::math::Vec place{1.F, 0.F};
        double timeout = kTimeouts[1];
        json_t* toJson() const;
        static Osd fromJson(const json_t* options);
    } osd;
    struct Network {
        std::string ip = "127.0.0.1";
        std::string port;
        bool enabled = false;
    } network;
    void readPanel(mft::Panel& panel) const;
    int nextPosition(int position, Gesture gesture) const;
    void service(double now = rack::system::getTime());
    static const char* statusText(State state);
    mft::Cell displayCell(int position, unsigned revealed = 0) const;
    unsigned played(int position, double now) const;
    mft::OsdView osdView(double now, bool held = false) const;
    std::string displayFrame() const;
    void selectPort(rack::midi::Port& port, mft::SavedPort selection);
    bool selectBank(int bank);
    bool canLearnTarget(const rack::engine::Module* target, Gesture gesture) const
    { return target != this || gesture == Gesture::Press; }
    void readTwister();
    Status status(int position = 0, int bank = -1, Gesture gesture = Gesture::Turn) const;
    MftAssignment::Result learn(int64_t moduleId,
                                int paramId,
                                int position = 0,
                                Gesture gesture = Gesture::Turn,
                                uint64_t expectedVisit = 0,
                                Warning shown = {});
    std::string mappingLabel(const rack::engine::ParamHandle* owner) const;
    void clear(int position = 0,
               int bank = -1,
               Gesture gesture = Gesture::Turn,
               uint64_t expectedVisit = 0);

   private:
    friend class Main<Mft>;
    void route(const ProcessArgs& args, Notices notices);
    static constexpr int kTurns = 2 * kPositions;
    static constexpr int kSlots = kTurns + kPositions;
    static int slotIndex(int position, Gesture gesture)
    { return static_cast<int>(gesture) * kPositions + position; }
    static Gesture gestureOf(int index)
    { return static_cast<Gesture>(index / kPositions); }
    static bool isPress(int index)
    { return gestureOf(index) == Gesture::Press; }

    struct Binding {
        unsigned revision{};
        mft::TwisterAddress address;
        bool toggle{};
        int8_t targetBank = -1;
    };
    struct Slot {
        MftAssignment assignment;
        std::atomic<Binding> binding{Binding{}};
        bool conflict{};
        uint8_t cc{};
        int lastTurn{};
    };
    struct Edit {
        unsigned revision : 31 = 0;
        unsigned learning : 1 = 0;
        uint16_t turnPositions{};
        uint16_t pressPositions{};

        uint64_t slots() const
        {
            return turnPositions | (uint64_t{turnPositions} << kPositions) |
                   (uint64_t{pressPositions} << kTurns);
        }
    };
    static_assert(std::atomic<Binding>::is_always_lock_free);

    static_assert(std::atomic<Edit>::is_always_lock_free);

    struct BankChoice {
        size_t afterMidi;
        unsigned session;
        unsigned revision;
        int bank;
    };

    struct Packet {
        int64_t frame;
        unsigned session;
        unsigned revision;
        uint8_t bytes[49];
        uint8_t size;
    };

    template <class T>
    struct Port : T {
        explicit Port(Mft& owner) : owner(owner)
        {
            T::setDeviceId(-1);
            pendingSelection = {this->getDriverId(), {}, true};
        }
        void setDeviceId(int id) override
        {
            pendingSelection = {};
            owner.session_.store(0);
            owner.noteStructureChange();
            T::setDeviceId(id);
        }
        Mft& owner;
        mft::SavedPort pendingSelection;
        void scan();
        void restore(mft::SavedPort saved)
        {
            this->setDriverId(saved.driver);
            setDeviceId(-1);
            pendingSelection = std::move(saved);
        }
        json_t* save();
    };

    static constexpr int kPacketLimit = 256;
    struct Input : Port<rack::midi::Input> {
        using Port::Port;
        ~Input() override
        { setDeviceId(-1); }
        void onMessage(const rack::midi::Message& message) override;

        std::atomic<Edit> edit{Edit{}};
        std::atomic<unsigned> overrun{0};
        std::atomic<size_t> reserved{0};
        rack::dsp::RingBuffer<Packet, kPacketLimit> packets;
    };

    struct Route {
        mft::TwisterAddress address;
        State hardware{};
        State state{};
        std::optional<uint8_t> feedbackValue;
        uint16_t played{};
        unsigned revision{};
        unsigned update{};
    };
    struct Report {
        unsigned session{};
        State state{};
        mft::TwisterRequest request;
        uint8_t bankCount{};
        uint8_t systemChannel{};
        int8_t bankPress = -1;
        unsigned choiceRevision{};
        unsigned bankRevision{};
        unsigned moving{};
        unsigned quiet{};
        int bankCommand = -1;
        int bank = -1;
        std::array<mft::ControlFace, kPositions> faces{};
        std::array<Route, kSlots> routes{};

        uint64_t choiceId() const
        { return (static_cast<uint64_t>(session) << 32) | choiceRevision; }
    };

    struct StatusContext {
        const Report& report;
        Status active;
        int configuredBanks{};
    };
    StatusContext statusContext() const;
    Status status(const StatusContext& context, int position, int bank, Gesture gesture) const;

    struct SavedMapping {
        int bank;
        int index;
        mft::TwisterAddress address;
        int64_t moduleId;
        int paramId;
        bool toggle{};
    };
    struct Restore {
        int64_t owner = -1;
        std::vector<SavedMapping> maps;
        mft::SavedPort input, output;
        int bank{};
    };
    std::optional<Restore> restore_;
    std::vector<SavedMapping> savedMappings() const;
    void scanPorts(double now);
    void restoreMappings();
    void unassign(int index, int bank);
    void takeReport();
    void watchPlayed(double now);
    void receiveConfig(const Packet& reply);
    void adoptLayout();
    State routeState(const mft::TwisterControl& knob,
                     Gesture gesture,
                     mft::TwisterAddress address) const;
    void routeBank(bool entered);
    void onMembersChange() override;
    void enterCvBank();
    void resetCv();
    void publishCv();
    void setCv(int index, uint8_t cc);
    void onBypass(const BypassEvent& event) override;
    struct Motion {
        unsigned known{};
        unsigned possible{};
    };
    unsigned turnSources(mft::TwisterAddress address) const;
    void play(const ProcessArgs& args, unsigned session, int count, Motion motion);
    MftAssignment::Result assign(const SavedMapping& map, bool takeOver = false);
    bool writePress(int index, uint8_t value);
    bool activate(int bank, bool physical, uint8_t value = 127);

    struct Seen {
        unsigned revision{};
        uint16_t played{};
        double until = -INFINITY;
    };
    std::array<Seen, kSlots> seen_{};
    uint64_t seenVisit_{};
    double serviced_ = -INFINITY;

    bool pendingReport_{};
    struct Sent {
        unsigned update{};
        bool retry{};
    };
    std::array<Sent, kSlots> sent_{};
    int lastBank_{};
    helper::RadioSwitches bankSwitches_{*this, PARAM_BANK, kBanks};
    double nextScan_{};
    unsigned latestChoice_{};
    unsigned nextSession_{};
    std::atomic<unsigned> session_{0};
    Input input_{*this};
    helper::Latest<BankChoice> choices_;
    static_assert(std::atomic<uint64_t>::is_always_lock_free);
    std::atomic<uint64_t> sentChoice_{0};
    std::atomic<bool> sendingBank_{false};
    Port<rack::midi::Output> output_{*this};
    std::array<std::array<Slot, kSlots>, kBanks> slots_;
    std::array<uint8_t, kSlots> banksBySlot_{};
    helper::Latest<Report> reports_;

    unsigned revision_{};
    struct Cv {
        int bank = -1;
        std::array<uint64_t, 128> slotsByNumber{};
        std::array<std::array<float, kSlots>, kBanks> volts{};
    };
    std::optional<Cv> cv_;
    uint64_t active_{};
    uint64_t held_{};
    uint64_t refresh_{};
    struct Knob {
        uint8_t bank;
        uint8_t index;
    };
    std::array<Knob, kPacketLimit> touched_{};
    std::array<MftFeedback, kPositions> feedback_;
    Report playing_;
    mft::TwisterConfig config_;
    int64_t replyDeadline_{};
    struct BlockedChannels {
        uint16_t rings{};
        uint16_t toggles{};

        void blockBoth(unsigned channels)
        {
            rings |= channels;
            toggles |= channels;
        }
    };
    std::array<BlockedChannels, 128> blockedFeedback_;
};

extern template class Main<Mft>;
