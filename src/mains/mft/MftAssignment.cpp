#include "MftAssignment.hpp"
#include "Mft.hpp"
#include "MftPanel.hpp"

#include "../../plugin.hpp"
#include "../../theme/Palette.hpp"

#include <bit>
#include <cmath>
#include <set>

namespace {

constexpr std::array kMappingKeys{"turns", "shifted", "presses"};

rack::engine::ParamQuantity* boundedQuantity(rack::engine::Module* module, int paramId)
{
    if (!module || paramId < 0 || paramId >= module->getNumParams() ||
        static_cast<size_t>(paramId) >= module->paramQuantities.size())
        return nullptr;
    auto* quantity = module->getParamQuantity(paramId);
    return quantity && quantity->isBounded() ? quantity : nullptr;
}

json_t* portJson(const mft::SavedPort& saved)
{
    auto* port = json_pack("{s:I}", "driver", saved.driver);
    if (saved.discover) json_object_set_new(port, "discover", json_true());
    if (!saved.device.empty())
        json_object_set_new(port, "deviceName", json_string(saved.device.c_str()));
    return port;
}

mft::SavedPort savedPort(json_t* port)
{
    mft::SavedPort saved;
    if (json_unpack(port, "{s:I}", "driver", &saved.driver)) return {};
    if (const auto* name = json_string_value(json_object_get(port, "deviceName")))
        saved.device = name;
    saved.discover = json_is_true(json_object_get(port, "discover"));
    return saved;
}

void release(rack::engine::ParamHandle* handle)
{
    if (!handle) return;
    APP->engine->removeParamHandle(handle);
    delete handle;
}

}  // namespace

MftAssignment::~MftAssignment()
{ clear(); }

const rack::engine::ParamHandle* MftAssignment::liveHandle() const
{
    const auto* handle = handle_.load();
    return handle && handle->module ? handle : nullptr;
}

void MftAssignment::clear()
{ release(handle_.exchange(nullptr)); }

MftAssignment::Result MftAssignment::learn(int64_t moduleId,
                                           int paramId,
                                           bool takeOver,
                                           std::string label)
{
    if (!boundedQuantity(APP->engine->getModule(moduleId), paramId)) return Result::InvalidTarget;

    const auto* current = handle_.load();
    if (current && current->moduleId == moduleId && current->paramId == paramId)
        return Result::Assigned;

    auto* candidate = new rack::engine::ParamHandle{};
    candidate->color = palette::rgb(palette::Color::orchid);
    candidate->text = std::move(label);
    APP->engine->addParamHandle(candidate);
    APP->engine->updateParamHandle(candidate, moduleId, paramId, takeOver);
    if (candidate->moduleId < 0) {
        release(candidate);
        return Result::Conflict;
    }
    release(handle_.exchange(candidate));
    return Result::Assigned;
}

rack::engine::ParamQuantity* MftAssignment::target() const
{
    const auto* handle = handle_.load();
    return handle ? boundedQuantity(handle->module, handle->paramId) : nullptr;
}

std::optional<float> MftAssignment::read() const
{
    if (auto* quantity = target()) {
        const float scaled = quantity->getScaledValue();
        if (std::isfinite(scaled)) return scaled;
    }
    return std::nullopt;
}

void MftAssignment::write(float scaled) const
{
    if (!std::isfinite(scaled)) return;
    if (auto* quantity = target()) quantity->setScaledValue(scaled);
}

std::vector<Mft::SavedMapping> Mft::savedMappings() const
{
    std::vector<SavedMapping> maps;
    for (int bank = 0; bank < kBanks; ++bank) {
        for (int index = 0; index < kSlots; ++index) {
            const auto& slot = slots_[bank][index];
            if (const auto* handle = slot.assignment.liveHandle()) {
                const auto binding = slot.binding.load();
                maps.push_back({bank, index, binding.address, handle->moduleId, handle->paramId,
                                binding.toggle});
            }
        }
    }
    return maps;
}

template <class T>
json_t* Mft::Port<T>::save()
{
    if (pendingSelection.wantsDevice()) return portJson(pendingSelection);
    return this->toJson();
}

json_t* Mft::dataToJson()
{
    auto* data = json_pack("{s:I,s:o,s:o}", "owner", static_cast<json_int_t>(id), "input",
                           restore_ ? portJson(restore_->input) : input_.save(), "output",
                           restore_ ? portJson(restore_->output) : output_.save());
    json_object_set_new(data, "bank", json_integer(restore_ ? restore_->bank : lastBank_));
    json_object_set_new(data, "advance", json_integer(static_cast<int>(advance)));
    json_object_set_new(
        data, "display",
        json_pack("{s:i,s:b,s:b,s:b,s:b,s:b,s:b}", "labels", static_cast<int>(display.labels),
                  "units", display.units, "secondaryValues", display.secondaryValues, "light",
                  display.light, "knobColor", display.knobColor, "topBar", display.topBar, "caps",
                  display.caps));
    auto* options = json_object_get(data, "display");
    json_object_set_new(options, "decimals", json_integer(display.decimals));
    json_object_set_new(options, "lengths", display.lengthsJson());
    json_object_set_new(data, "network",
                        json_pack("{s:s,s:s,s:b}", "ip", network.ip.c_str(), "port",
                                  network.port.c_str(), "enabled", network.enabled));
    for (const auto* key : kMappingKeys)
        json_object_set_new(data, key, json_array());
    for (const auto& map : restore_ ? restore_->maps : savedMappings()) {
        auto* entry = json_pack("{s:i,s:i,s:i,s:i,s:I,s:i}", "bank", map.bank, "position",
                                map.index % kPositions, "channel", map.address.channel, "number",
                                map.address.number, "moduleId",
                                static_cast<json_int_t>(map.moduleId), "paramId", map.paramId);
        if (map.toggle) json_object_set_new(entry, "toggle", json_true());
        json_array_append_new(json_object_get(data, kMappingKeys[map.index / kPositions]), entry);
    }
    return data;
}

void Mft::dataFromJson(json_t* data)
{
    session_.store(0);
    resetCv();
    auto& saved = restore_.emplace(Restore{});
    network = {};
    json_int_t owner;
    if (json_unpack(data, "{s:I}", "owner", &owner) || owner != id || id < 0) return;
    saved.owner = owner;
    const auto bank = json_integer_value(json_object_get(data, "bank"));
    if (bank >= 0 && bank < kBanks) saved.bank = bank;
    const char* ip;
    const char* port;
    int enabled;
    if (!json_unpack(json_object_get(data, "network"), "{s:s,s:s,s:b}", "ip", &ip, "port", &port,
                     "enabled", &enabled) &&
        std::string_view(ip).size() <= 15)
        network = {ip, port, enabled != 0};
    json_int_t mode;
    advance = !json_unpack(data, "{s:I}", "advance", &mode) && mode >= 0 &&
                      mode <= static_cast<int>(Advance::OverwriteAssigned)
                  ? static_cast<Advance>(mode)
                  : Advance::SkipAssigned;
    display = {};
    if (const auto* options = json_object_get(data, "display")) {
        const auto labels = json_integer_value(json_object_get(options, "labels"));
        if (labels >= 0 && labels <= static_cast<int>(Display::Labels::Parameter))
            display.labels = static_cast<Display::Labels>(labels);
        auto* decimals = json_object_get(options, "decimals");
        const auto digits = json_integer_value(decimals);
        if (json_is_integer(decimals) && digits >= -1 && digits <= Display::kMaxDecimals)
            display.decimals = digits;
        const auto* lengths = json_object_get(options, "lengths");
        for (size_t i = 0; i < display.lengths.size(); ++i) {
            const auto length = json_integer_value(json_array_get(lengths, i));
            if (length > 0 && length <= Display::kMaxLength) display.lengths[i] = length;
        }
        display.units = !json_is_false(json_object_get(options, "units"));
        display.secondaryValues = json_is_true(json_object_get(options, "secondaryValues"));
        display.light = json_is_true(json_object_get(options, "light"));
        auto* color = json_object_get(options, "knobColor");
        display.knobColor = json_is_true(color ? color : json_object_get(options, "detent"));
        display.topBar = json_is_true(json_object_get(options, "topBar"));
        display.caps = json_is_true(json_object_get(options, "caps"));
    }
    saved.input = savedPort(json_object_get(data, "input"));
    saved.output = savedPort(json_object_get(data, "output"));
    std::array<uint64_t, kBanks> seen{};
    for (auto gesture : {Gesture::Turn, Gesture::Press, Gesture::Shifted}) {
        auto* maps = json_object_get(data, kMappingKeys[static_cast<int>(gesture)]);
        size_t index;
        json_t* map;
        json_array_foreach(maps, index, map)
        {
            json_int_t bank, position, channel, number, moduleId, paramId;
            if (json_unpack(map, "{s:I,s:I,s:I,s:I,s:I,s:I}", "bank", &bank, "position", &position,
                            "channel", &channel, "number", &number, "moduleId", &moduleId,
                            "paramId", &paramId) ||
                bank < 0 || bank >= kBanks || position < 0 || position >= kPositions ||
                channel < 0 || channel >= 16 || number < 0 || number >= 128 || moduleId < 0 ||
                paramId < 0 || paramId > INT_MAX)
                continue;
            const auto* toggle = json_object_get(map, "toggle");
            if (toggle && (gesture != Gesture::Press || !json_is_boolean(toggle))) continue;
            const auto slot = slotIndex(static_cast<int>(position), gesture);
            if (seen[bank] & (1ULL << slot)) continue;
            seen[bank] |= 1ULL << slot;
            saved.maps.push_back({static_cast<int>(bank),
                                  slot,
                                  {static_cast<uint8_t>(channel), static_cast<uint8_t>(number)},
                                  moduleId,
                                  static_cast<int>(paramId),
                                  json_is_true(toggle)});
        }
    }
}

void Mft::restoreMappings()
{
    std::set<const rack::engine::ParamHandle*> releasable;
    for (auto& bank : slots_) {
        for (auto& slot : bank) {
            slot.conflict = false;
            if (const auto* handle = slot.assignment.liveHandle()) releasable.insert(handle);
        }
    }
    std::set<std::pair<int64_t, int>> requested;
    for (const auto& map : restore_->maps) {
        auto& slot = slots_[map.bank][map.index];
        slot.conflict = !requested.emplace(map.moduleId, map.paramId).second;
    }

    bool changed;
    do {
        changed = false;
        for (const auto& map : restore_->maps) {
            auto& slot = slots_[map.bank][map.index];
            const auto* owner = APP->engine->getParamHandle(map.moduleId, map.paramId);
            if (owner && owner->module && !releasable.contains(owner)) slot.conflict = true;
            if (slot.conflict && releasable.erase(slot.assignment.liveHandle())) changed = true;
        }
    } while (changed);

    for (int bank = 0; bank < kBanks; ++bank)
        for (int index = 0; index < kSlots; ++index)
            if (!slots_[bank][index].conflict) unassign(index, bank);
    for (const auto& map : restore_->maps) {
        auto& slot = slots_[map.bank][map.index];
        if (!slot.conflict) slot.conflict = assign(map) == MftAssignment::Result::Conflict;
    }
    restore_.reset();
}

Mft::StatusContext Mft::statusContext() const
{
    const auto& report = reports_.value();
    const auto session = session_.load();
    if (!session) return {report, {}};
    if (report.session != session) return {report, {State::Reading}};
    Status active{report.state, report.bank, report.bank < 0 ? 0 : report.bankCount};
    active.bankVisit = (static_cast<uint64_t>(session) << 32) | report.bankRevision;
    return {report, active, report.bankCount};
}

Mft::Status Mft::status(int position, int bank, Gesture gesture) const
{ return status(statusContext(), position, bank, gesture); }

Mft::Status Mft::status(const StatusContext& context, int position, int bank, Gesture gesture) const
{
    auto result = context.active;
    if (position < 0 || position >= kPositions) return result;
    const int index = slotIndex(position, gesture);
    const auto occupiedBanks = banksBySlot_[index];
    result.saved = occupiedBanks != 0;
    result.missingBanks = context.configuredBanks && (occupiedBanks >> context.configuredBanks);
    if (bank == -1 && result.bank == -1) {
        for (const auto& page : slots_) {
            if (!page[index].conflict) continue;
            result.conflict = true;
            break;
        }
        return result;
    }
    if (bank == -1) bank = result.bank;
    if (bank < 0 || bank >= kBanks) return result;
    if (bank == result.bank) result.state = context.report.routes[index].state;
    const auto& slot = slots_[bank][index];
    result.conflict = slot.conflict;
    if (const auto* handle = slot.assignment.liveHandle()) {
        result.assignedBank = bank;
        result.moduleId = handle->moduleId;
        result.paramId = handle->paramId;
        if (context.configuredBanks && bank >= context.configuredBanks)
            result.state = State::Changed;
    }
    return result;
}

void Mft::readPanel(mft::Panel& panel) const
{
    const auto context = statusContext();
    for (int position = 0; position < kPositions; ++position) {
        auto& pad = panel.pads[position];
        pad.face =
            context.active.bank < 0 ? std::nullopt : std::optional{context.report.faces[position]};
        for (const auto gesture : mft::kGestures)
            pad.rows[static_cast<int>(gesture)] = status(context, position, -1, gesture);
    }
}

int Mft::nextPosition(int position, Gesture gesture) const
{
    if (advance == Advance::Disabled) return -1;
    for (++position; position < kPositions; ++position) {
        const auto next = status(position, -1, gesture);
        if (playable(next.state) && (advance == Advance::OverwriteAssigned || next.moduleId < 0))
            return position;
    }
    return -1;
}

std::string Mft::mappingLabel(const rack::engine::ParamHandle* owner) const
{
    for (auto mapped = input_.edit.load().slots(); mapped; mapped &= mapped - 1) {
        const int index = std::countr_zero(mapped);
        for (auto banks = banksBySlot_[index]; banks; banks &= banks - 1) {
            const auto& slot = slots_[std::countr_zero(banks)][index];
            if (const auto* handle = slot.assignment.liveHandle(); handle && handle == owner)
                return handle->text;
        }
    }
    return "Existing Rack mapping";
}

MftAssignment::Result Mft::learn(int64_t moduleId,
                                 int paramId,
                                 int position,
                                 Gesture gesture,
                                 uint64_t expectedVisit,
                                 Warning shown)
{
    takeReport();
    const auto current = status(position, -1, gesture);
    if (position < 0 || position >= kPositions || !current.canLearn(expectedVisit))
        return MftAssignment::Result::InvalidTarget;
    const int index = slotIndex(position, gesture);
    const bool takeOver = shown.owner && shown.moduleId == moduleId && shown.paramId == paramId &&
                          APP->engine->getParamHandle(moduleId, paramId) == shown.owner;
    const auto result = assign({current.bank, index, reports_.value().routes[index].address,
                                moduleId, paramId, isToggle(current.state)},
                               takeOver);
    if (result == MftAssignment::Result::Assigned) slots_[current.bank][index].conflict = false;
    service();
    return result;
}

MftAssignment::Result Mft::assign(const SavedMapping& map, bool takeOver)
{
    auto& slot = slots_[map.bank][map.index];
    auto label = string::f("MFT · Bank %d · Knob %d · %s", map.bank + 1, map.index % kPositions + 1,
                           kGestureLabels[static_cast<int>(gestureOf(map.index))]);
    auto edit = input_.edit.load();
    edit.learning = true;
    input_.edit.store(edit);
    const auto result =
        slot.assignment.learn(map.moduleId, map.paramId, takeOver, std::move(label));
    if (result == MftAssignment::Result::Assigned) {
        banksBySlot_[map.index] |= 1U << map.bank;
        auto& positions = isPress(map.index) ? edit.pressPositions : edit.turnPositions;
        positions |= 1U << (map.index % kPositions);
        slot.binding.store({++edit.revision, map.address, map.toggle});
    }
    edit.learning = false;
    input_.edit.store(edit);
    return result;
}

void Mft::clear(int position, int bank, Gesture gesture, uint64_t expectedVisit)
{
    if (bank == -1 || expectedVisit) {
        takeReport();
        const auto current = status();
        if (!current.onBankVisit(expectedVisit) || (bank != -1 && bank != current.bank)) return;
        bank = current.bank;
    }
    if (bank < 0 || bank >= kBanks || position < 0 || position >= kPositions) return;
    const int index = slotIndex(position, gesture);
    slots_[bank][index].conflict = false;
    unassign(index, bank);
}

void Mft::unassign(int index, int bank)
{
    if (!(banksBySlot_[index] & (1U << bank))) return;
    auto& slot = slots_[bank][index];
    slot.binding.store({});
    slot.assignment.clear();
    auto edit = input_.edit.load();
    ++edit.revision;
    banksBySlot_[index] &= ~(1U << bank);
    const int position = index % kPositions;
    if (isPress(index)) {
        if (!banksBySlot_[index]) edit.pressPositions &= ~(1U << position);
    }
    else if (!banksBySlot_[position] && !banksBySlot_[position + kPositions])
        edit.turnPositions &= ~(1U << position);
    input_.edit.store(edit);
}

namespace {

using mft::SwitchAction;

bool receivesSwitchCc(const mft::TwisterControl& control)
{
    const auto action = control.switchAction;
    return action != SwitchAction::NoteHold && action != SwitchAction::NoteToggle &&
           action != SwitchAction::Program && action != SwitchAction::McuButton;
}

bool ordinarySwitchCc(const mft::TwisterControl& control)
{
    const auto action = control.switchAction;
    return action == SwitchAction::CcHold || action == SwitchAction::CcToggle ||
           action == SwitchAction::Reset || action == SwitchAction::InvertedReset;
}

bool sendsSwitchCc(const mft::TwisterControl& control, bool suppressShift)
{ return ordinarySwitchCc(control) || (!suppressShift && control.isShiftSwitch()); }

bool sendsTurnCc(const mft::TwisterControl& control)
{
    const auto type = control.encoderType;
    return type != mft::kNote && type != mft::kDisabled && type != mft::kMcuFader &&
           type != mft::kProgramChange;
}

bool superKnobCc(const mft::TwisterControl& control, mft::TwisterAddress address)
{
    return control.superKnob && (control.turn.number ^ 64) == address.number &&
           (control.turn.channel == address.channel ||
            (control.isShiftSwitch() && control.shift.channel == address.channel));
}

bool sendsTurnAt(const mft::TwisterControl& control, mft::TwisterAddress address)
{
    return sendsTurnCc(control) &&
           (control.turn == address || (control.isShiftSwitch() && control.shift == address) ||
            superKnobCc(control, address));
}

bool sendsBankSelect(const std::array<mft::TwisterControl, 16>& controls,
                     mft::TwisterAddress address)
{
    if (address.number != 0 && address.number != 32) return false;
    bool program = false;
    bool source = false;
    for (const auto& control : controls) {
        const bool base = control.turn.channel == address.channel;
        const bool shifted = control.shift.channel == address.channel;
        if (control.encoderType == mft::kProgramChange &&
            (base || (shifted && control.isShiftSwitch())))
            program = true;
        if (control.encoderType == mft::kAbsoluteCc && control.turn.number == address.number &&
            (base || shifted))
            source = true;
    }
    return program && source;
}

bool velocitySelector(const mft::TwisterLayout& layout, int bank, int destination)
{
    if (bank < 0 || bank == destination) return false;
    for (const auto& control : layout.controls[bank]) {
        if (control.press.channel == layout.systemChannel && control.press.number == destination &&
            control.encoderType == mft::kSwitchVelocity && ordinarySwitchCc(control))
            return true;
    }
    return false;
}

bool ambiguousActivation(const mft::TwisterLayout& layout, int sourceBank, uint8_t bank)
{
    const mft::TwisterAddress activation{layout.systemChannel, bank};
    for (int i = 0; i < layout.bankCount; ++i) {
        if (sourceBank >= 0 && sourceBank != i) continue;
        if (sendsBankSelect(layout.controls[i], activation)) return true;
        for (const auto& control : layout.controls[i]) {
            if (control.press == activation && control.isShiftSwitch() &&
                !layout.suppressShiftSwitch)
                return true;
            if (sendsTurnAt(control, activation)) return true;
        }
    }
    return false;
}

}  // namespace

void Mft::adoptLayout()
{
    const auto& layout = *config_.layout();
    playing_.bankCount = layout.bankCount;
    playing_.systemChannel = layout.systemChannel;
    playing_.state = State::SelectingBank;
    const int bankToSelect = choices_.value().bank;
    playing_.bankCommand = bankToSelect < layout.bankCount ? bankToSelect : 0;

    blockedFeedback_ = {};
    const auto animations =
        (1U << layout.encoderAnimationChannel) | (1U << layout.switchAnimationChannel);
    for (int bank = 0; bank < layout.bankCount; ++bank) {
        for (const auto& control : layout.controls[bank]) {
            const auto type = control.encoderType;
            const auto pressChannel = 1U << control.press.channel;
            auto& press = blockedFeedback_[control.press.number];
            press.blockBoth(animations & ~pressChannel);
            if (receivesSwitchCc(control)) {
                press.rings |= pressChannel;
                if (control.switchAction != SwitchAction::CcToggle || type == mft::kSwitchVelocity)
                    press.toggles |= pressChannel;
            }

            const auto turn = control.turn;
            if (type == mft::kAbsoluteCc || type == mft::kSwitchVelocity ||
                type == mft::kRelative || type == mft::kMouseDrag || type == mft::kMouseScroll) {
                const auto block = [&](uint8_t number, uint8_t channel) {
                    blockedFeedback_[number].toggles |= 1U << channel;
                    if (type != mft::kAbsoluteCc) blockedFeedback_[number].rings |= 1U << channel;
                };
                block(turn.number, turn.channel);
                if (control.isShiftSwitch() && type != mft::kMouseScroll)
                    block(layout.suppressShiftSwitch ? control.press.number : turn.number,
                          control.shift.channel);
            }
            if (type == mft::kVpot && turn.number + 32 < 128)
                blockedFeedback_[turn.number + 32].blockBoth((1U << turn.channel) |
                                                             (1U << control.shift.channel));
        }
    }
}

Mft::State Mft::routeState(const mft::TwisterControl& knob,
                           Gesture gesture,
                           mft::TwisterAddress address) const
{
    const auto& layout = *config_.layout();
    const auto& controls = layout.controls[playing_.bank];
    const auto blocked = blockedFeedback_[address.number];
    const auto action = knob.switchAction;
    const bool press = gesture == Gesture::Press;
    const bool shifted = gesture == Gesture::Shifted;
    if (shifted && !knob.isShiftSwitch()) return State::Unsupported;
    const auto cc = address.number;
    const bool sequencer = layout.bankCount == 4 && address.channel == 7;
    const bool safeChannel = address.channel != layout.systemChannel &&
                             !(sequencer && (cc == 14 || cc == 15 || (cc >= 20 && cc <= 27) ||
                                             (cc >= 102 && cc <= 117)));
    if (press) {
        if (knob.isShiftSwitch()) return State::Shift;
        if ((action != SwitchAction::CcHold && action != SwitchAction::CcToggle) ||
            knob.encoderType == mft::kSwitchVelocity)
            return State::UnsupportedPress;
    }
    else {
        if (knob.encoderType != mft::kAbsoluteCc) return State::Unsupported;
        if (!safeChannel || action == SwitchAction::Reset || action == SwitchAction::InvertedReset)
            return State::Ambiguous;
    }

    if (press || shifted) {
        if (sendsBankSelect(controls, address)) return State::Ambiguous;
        if (sequencer && ((cc >= 10 && cc <= 15) || (cc >= 20 && cc <= 31) ||
                          (cc >= 40 && cc <= 43) || (cc >= 106 && cc <= 109)))
            return State::Ambiguous;
    }
    if (press && address.channel == layout.systemChannel) {
        if (address.number < layout.bankCount) return State::BankSelector;
        if (action == SwitchAction::CcToggle && cc >= 64 && cc <= 101) return State::Ambiguous;
        if (address.number >= 8 && address.number < 8 + 6 * layout.bankCount)
            return State::Ambiguous;
    }
    const auto channel = 1U << address.channel;
    if (!press && (blocked.rings & channel)) return State::Ambiguous;

    for (const auto& control : controls) {
        if (press && &control != &knob && control.press == address &&
            sendsSwitchCc(control, layout.suppressShiftSwitch))
            return State::Ambiguous;
        if (gesture == Gesture::Turn
                ? control.encoderType == mft::kNote || control.encoderType == mft::kDisabled
                : !sendsTurnCc(control))
            continue;
        if ((press || shifted || &control != &knob) && control.turn == address)
            return State::Ambiguous;
        if ((!shifted || &control != &knob) && control.isShiftSwitch() && control.shift == address)
            return State::Ambiguous;
        if (superKnobCc(control, address)) return State::Ambiguous;
    }
    if (press && action == SwitchAction::CcToggle)
        return safeChannel && !(blocked.toggles & channel) ? State::Toggle : State::ToggleInputOnly;
    return State::Ready;
}

unsigned Mft::turnSources(mft::TwisterAddress address) const
{
    const auto& controls = config_.layout()->controls[playing_.bank];
    unsigned sources = 0;
    for (int i = 0; i < kPositions; ++i)
        if (sendsTurnAt(controls[i], address)) sources |= 1U << i;
    return sources;
}

void Mft::routeBank(bool entered)
{
    const auto& layout = *config_.layout();
    const int bank = playing_.bank;
    active_ = 0;
    for (int i = 0; i < kSlots; ++i) {
        const bool press = isPress(i);
        auto& route = playing_.routes[i];
        const auto binding = slots_[bank][i].binding.load();
        if (entered || route.revision != binding.revision) {
            const int position = i % kPositions;
            const auto& knob = layout.controls[bank][position];
            const auto gesture = gestureOf(i);
            if (entered) {
                if (gesture == Gesture::Turn) playing_.faces[position] = knob;
                route.address = press                         ? knob.press
                                : gesture == Gesture::Shifted ? knob.shift
                                                              : knob.turn;
                route.hardware = routeState(knob, gesture, route.address);
            }
            route.state = route.hardware;
            if (binding.revision &&
                (binding.address != route.address ||
                 (playable(route.hardware) && binding.toggle != isToggle(route.hardware))))
                route.state = State::Changed;
            route.revision = binding.revision;
            route.feedbackValue.reset();
            refresh_ |= 1ULL << i;
            if (press)
                held_ &= ~(1ULL << i);
            else if (!entered && gesture == Gesture::Turn && !knob.isShiftSwitch()) {
                feedback_[position] = {};
                playing_.moving &= ~(1U << position);
                playing_.quiet &= ~(1U << position);
            }
            else
                feedback_[position].forgetRing(gesture == Gesture::Shifted);
        }
        if (binding.revision &&
            ((!press && route.state == State::Ready) || route.state == State::Toggle))
            active_ |= 1ULL << i;
    }
    refresh_ &= active_;
}

void Mft::writePress(int index, uint8_t value)
{
    const auto bit = 1ULL << index;
    const bool down = value == 127;
    const auto& route = playing_.routes[index];
    const bool toggle = isToggle(route.state);
    const auto& slot = slots_[playing_.bank][index];
    const float endpoint = down ? 1.F : 0.F;
    if (toggle) {
        refresh_ |= active_ & bit;
        if (slot.assignment.read() == endpoint) return;
    }
    else if (down == bool(held_ & bit))
        return;
    if (slot.binding.load().revision != route.revision || session_.load() != playing_.session)
        return;
    slot.assignment.write(endpoint);
    if (!toggle) held_ ^= bit;
}

bool Mft::activate(int bank, bool physical, uint8_t value)
{
    if (physical && playing_.bank < 0 && playing_.state != State::Ambiguous) return false;

    const auto& layout = *config_.layout();
    if (bank >= layout.bankCount) return false;
    if (value != 127 && !velocitySelector(layout, playing_.bank, bank)) return false;

    if (bank == playing_.bank) {
        if (playing_.bankCommand >= 0) {
            playing_.bankCommand = -1;
            reports_.publish(playing_);
        }
        return false;
    }
    playing_.bankCommand = -1;
    active_ = refresh_ = 0;
    ++playing_.bankRevision;
    if (value != 127 || (physical && ambiguousActivation(layout, playing_.bank, bank))) {
        held_ = 0;
        playing_.bank = -1;
        playing_.state = State::Ambiguous;
    }
    else {
        for (auto held = held_; held; held &= held - 1)
            writePress(std::countr_zero(held), 0);
        held_ = 0;
        playing_.bank = bank;
        playing_.state = State::Ready;
        routeBank(true);
        if (cv_) enterCvBank();
    }
    reports_.publish(playing_);
    return true;
}
