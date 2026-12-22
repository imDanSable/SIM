#include "Mem.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <utility>

bool MemReadResult::hasChannel(const int channel) const
{
    if (channel < 0 || channel >= PORT_MAX_CHANNELS) { return false; }
    const auto mask = static_cast<std::uint16_t>(1U << channel);
    return (validMask & mask) != 0U;
}

float MemReadResult::value(const int channel) const
{
    if (!hasChannel(channel)) { return 0.0F; }
    return values[static_cast<std::size_t>(channel)];
}

bool MemStorage::equalAddress(const float lhs, const float rhs)
{ return std::fabs(lhs - rhs) <= std::numeric_limits<float>::epsilon(); }

int MemStorage::size() const
{ return slotCount; }

float MemStorage::addressAt(const int index) const
{
    assert(index >= 0);
    assert(index < slotCount);
    return slots[static_cast<std::size_t>(index)].address;
}

void MemStorage::writeFull(const float address,
                           const std::array<float, PORT_MAX_CHANNELS>& values,
                           const int channelCount)
{
    readCacheValid = false;
    const Slot slot = makeFullSlot(address, values, channelCount);
    if (removeEqualAddresses(address) > 0) {
        insertSlot(slot);
        return;
    }
    if (slotCount == kAddressCapacity) { removeIndex(nearestIndex(address)); }
    insertSlot(slot);
}

void MemStorage::writeChannel(const float address, const int channel, const float value)
{
    if (channel < 0 || channel >= PORT_MAX_CHANNELS) { return; }

    readCacheValid = false;
    const int index = ensureSlot(address);
    Slot& slot = slots[static_cast<std::size_t>(index)];
    slot.values[static_cast<std::size_t>(channel)] = value;
    slot.validMask = static_cast<std::uint16_t>(slot.validMask | (1U << channel));
    slot.channelCount = std::max(slot.channelCount, channel + 1);
}

void MemStorage::reset()
{
    slotCount = 0;
    readCacheValid = false;
    cachedReadIndex = -1;
}

MemReadResult MemStorage::readClosest(const float address)
{
    if (slotCount == 0) {
        readCacheValid = false;
        return {};
    }

    if (readCacheValid && cachedReadIndex >= 0 && cachedReadIndex < slotCount) {
        if (equalAddress(cachedReadAddress, address)) { return readSlot(cachedReadIndex); }
        if (cachedIndexStillNearest(address)) {
            cachedReadAddress = address;
            return readSlot(cachedReadIndex);
        }
    }

    cachedReadAddress = address;
    cachedReadIndex = nearestIndex(address);
    readCacheValid = true;
    return readSlot(cachedReadIndex);
}

json_t* MemStorage::toJson() const
{
    json_t* rootJ = json_object();
    json_t* slotsJ = json_array();
    for (int index = 0; index < slotCount; ++index) {
        const Slot& slot = slots[static_cast<std::size_t>(index)];
        json_t* slotJ = json_object();
        json_object_set_new(slotJ, "address", json_real(slot.address));
        json_object_set_new(slotJ, "validMask", json_integer(slot.validMask));
        json_object_set_new(slotJ, "channelCount", json_integer(slot.channelCount));

        json_t* valuesJ = json_array();
        for (int channel = 0; channel < PORT_MAX_CHANNELS; ++channel) {
            json_array_append_new(valuesJ,
                                  json_real(slot.values[static_cast<std::size_t>(channel)]));
        }
        json_object_set_new(slotJ, "values", valuesJ);
        json_array_append_new(slotsJ, slotJ);
    }
    json_object_set_new(rootJ, "slots", slotsJ);
    return rootJ;
}

void MemStorage::fromJson(json_t* rootJ)
{
    reset();
    const json_t* slotsJ = json_object_get(rootJ, "slots");
    if (!json_is_array(slotsJ)) { return; }

    const std::size_t jsonSlotCount =
        std::min(json_array_size(slotsJ), static_cast<std::size_t>(kAddressCapacity));
    for (std::size_t index = 0; index < jsonSlotCount; ++index) {
        const json_t* slotJ = json_array_get(slotsJ, index);
        if (!json_is_object(slotJ)) { continue; }

        Slot slot{};
        if (const json_t* addressJ = json_object_get(slotJ, "address")) {
            slot.address = static_cast<float>(json_number_value(addressJ));
        }
        if (const json_t* validMaskJ = json_object_get(slotJ, "validMask")) {
            slot.validMask = static_cast<std::uint16_t>(json_integer_value(validMaskJ));
        }
        if (const json_t* channelCountJ = json_object_get(slotJ, "channelCount")) {
            slot.channelCount = std::clamp(static_cast<int>(json_integer_value(channelCountJ)), 0,
                                           PORT_MAX_CHANNELS);
        }

        const json_t* valuesJ = json_object_get(slotJ, "values");
        if (json_is_array(valuesJ)) {
            const std::size_t valueCount =
                std::min(json_array_size(valuesJ), static_cast<std::size_t>(PORT_MAX_CHANNELS));
            for (std::size_t channel = 0; channel < valueCount; ++channel) {
                slot.values[channel] =
                    static_cast<float>(json_number_value(json_array_get(valuesJ, channel)));
            }
        }

        slots[static_cast<std::size_t>(slotCount)] = slot;
        ++slotCount;
    }
    std::sort(slots.begin(), slots.begin() + slotCount,
              [](const Slot& lhs, const Slot& rhs) { return lhs.address < rhs.address; });
    readCacheValid = false;
    cachedReadIndex = -1;
}

std::uint16_t MemStorage::makeValidMask(const int channelCount)
{
    if (channelCount <= 0) { return 0U; }
    if (channelCount >= PORT_MAX_CHANNELS) { return std::numeric_limits<std::uint16_t>::max(); }
    return static_cast<std::uint16_t>((1U << channelCount) - 1U);
}

MemStorage::Slot MemStorage::makeFullSlot(const float address,
                                          const std::array<float, PORT_MAX_CHANNELS>& values,
                                          const int channelCount)
{
    const int clampedChannelCount = std::clamp(channelCount, 0, PORT_MAX_CHANNELS);
    return Slot{.address = address,
                .values = values,
                .validMask = makeValidMask(clampedChannelCount),
                .channelCount = clampedChannelCount};
}

int MemStorage::ensureSlot(const float address)
{
    const int existingIndex = exactIndex(address);
    if (existingIndex >= 0) {
        Slot slot = slots[static_cast<std::size_t>(existingIndex)];
        slot.address = address;
        removeEqualAddresses(address);
        insertSlot(slot);
        return exactIndex(slot.address);
    }

    if (slotCount == kAddressCapacity) { removeIndex(nearestIndex(address)); }

    insertSlot(Slot{.address = address});
    return exactIndex(address);
}

bool MemStorage::cachedIndexStillNearest(const float address) const
{
    assert(readCacheValid);
    assert(cachedReadIndex >= 0);
    assert(cachedReadIndex < slotCount);

    const int cachedIndex = cachedReadIndex;
    const float cachedSlotAddress = slots[static_cast<std::size_t>(cachedIndex)].address;
    if (cachedIndex > 0) {
        const float previousAddress = slots[static_cast<std::size_t>(cachedIndex - 1)].address;
        const float previousMidpoint =
            previousAddress + ((cachedSlotAddress - previousAddress) * 0.5F);
        if (address <= previousMidpoint) { return false; }
    }
    if (cachedIndex + 1 < slotCount) {
        const float nextAddress = slots[static_cast<std::size_t>(cachedIndex + 1)].address;
        const float nextMidpoint = cachedSlotAddress + ((nextAddress - cachedSlotAddress) * 0.5F);
        if (address > nextMidpoint) { return false; }
    }
    return true;
}

int MemStorage::lowerBound(const float address) const
{
    const auto* it =
        std::lower_bound(slots.begin(), slots.begin() + slotCount, address,
                         [](const Slot& slot, float addr) { return slot.address < addr; });
    return static_cast<int>(std::distance(slots.begin(), it));
}

int MemStorage::exactIndex(const float address) const
{
    const int index = lowerBound(address);
    if (index < slotCount &&
        equalAddress(slots[static_cast<std::size_t>(index)].address, address)) {
        return index;
    }
    if (index > 0 && equalAddress(slots[static_cast<std::size_t>(index - 1)].address, address)) {
        return index - 1;
    }
    return -1;
}

int MemStorage::removeEqualAddresses(const float address)
{
    auto* newEnd = std::stable_partition(
        slots.begin(), slots.begin() + slotCount,
        [&](const Slot& slot) { return !equalAddress(slot.address, address); });
    const int removed = static_cast<int>(std::distance(newEnd, slots.begin() + slotCount));
    slotCount -= removed;
    return removed;
}

int MemStorage::nearestIndex(const float address) const
{
    assert(slotCount > 0);

    const int upperIndex = lowerBound(address);
    if (upperIndex == 0) { return 0; }
    if (upperIndex == slotCount) { return slotCount - 1; }

    const int lowerIndex = upperIndex - 1;
    const float lowerAddress = slots[static_cast<std::size_t>(lowerIndex)].address;
    const float upperAddress = slots[static_cast<std::size_t>(upperIndex)].address;
    const float lowerDistance = address - lowerAddress;
    const float upperDistance = upperAddress - address;
    return upperDistance < lowerDistance ? upperIndex : lowerIndex;
}

void MemStorage::removeIndex(const int index)
{
    assert(index >= 0);
    assert(index < slotCount);

    std::move(slots.begin() + index + 1, slots.begin() + slotCount, slots.begin() + index);
    --slotCount;
}

void MemStorage::insertSlot(const Slot& slot)
{
    assert(slotCount < kAddressCapacity);

    const int insertIndex = lowerBound(slot.address);
    std::move_backward(slots.begin() + insertIndex, slots.begin() + slotCount,
                       slots.begin() + slotCount + 1);
    slots[static_cast<std::size_t>(insertIndex)] = slot;
    ++slotCount;
}

MemReadResult MemStorage::readSlot(const int index) const
{
    const Slot& slot = slots[static_cast<std::size_t>(index)];
    return MemReadResult{.hasSlot = true,
                         .address = slot.address,
                         .values = slot.values,
                         .validMask = slot.validMask,
                         .channelCount = slot.channelCount};
}

Mem::Mem()
{
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    configInput(RESET_INPUT, "Reset");
    configInput(WRITE_ADDR_INPUT, "Write address");
    configInput(DATA_INPUT, "Data");
    configInput(WRITE_TRIG_INPUT, "Write trigger");
    configInput(READ_ADDR_INPUT, "Read address");
    configInput(READ_TRIG_INPUT, "Read trigger");
    configOutput(OUT_OUTPUT, "Data");
    configBypass(WRITE_ADDR_INPUT, OUT_OUTPUT);

    detectTrigger(resetTrigger_, 0.0F);
    for (auto& trigger : polyWriteTriggers_) {
        detectTrigger(trigger, 0.0F);
    }
    for (auto& trigger : polyReadTriggers_) {
        detectTrigger(trigger, 0.0F);
    }
}

json_t* Mem::dataToJson()
{
    MemStorage storage;
    for (;;) {
        const unsigned version = storageVersion_.load(std::memory_order_acquire);
        storage.slots = storage_.slots;
        storage.slotCount = storage_.slotCount;
        std::atomic_thread_fence(std::memory_order_acquire);
        if ((version & 1U) == 0U && storageVersion_.load(std::memory_order_relaxed) == version) {
            break;
        }
    }

    json_t* rootJ = json_object();
    json_object_set_new(rootJ, "version", json_integer(1));
    json_object_set_new(rootJ, "storage", storage.toJson());

    const int outputChannels = std::clamp(outputs[OUT_OUTPUT].getChannels(), 0, PORT_MAX_CHANNELS);
    json_t* outputJ = json_object();
    json_object_set_new(outputJ, "channels", json_integer(outputChannels));
    json_t* voltagesJ = json_array();
    for (int channel = 0; channel < outputChannels; ++channel) {
        json_array_append_new(
            voltagesJ,
            json_real(outputs[OUT_OUTPUT].getVoltage(static_cast<std::uint8_t>(channel))));
    }
    json_object_set_new(outputJ, "voltages", voltagesJ);
    json_object_set_new(rootJ, "output", outputJ);
    return rootJ;
}

void Mem::dataFromJson(json_t* rootJ)
{
    if (json_t* storageJ = json_object_get(rootJ, "storage")) { storage_.fromJson(storageJ); }

    previousWriteAddressValid_ = false;
    adoptWriteAddress_ = true;

    const json_t* outputJ = json_object_get(rootJ, "output");
    if (!json_is_object(outputJ)) { return; }

    int outputChannels = 1;
    if (const json_t* channelsJ = json_object_get(outputJ, "channels")) {
        outputChannels =
            std::clamp(static_cast<int>(json_integer_value(channelsJ)), 1, PORT_MAX_CHANNELS);
    }

    std::array<float, PORT_MAX_CHANNELS> voltages{};
    const json_t* voltagesJ = json_object_get(outputJ, "voltages");
    if (json_is_array(voltagesJ)) {
        const std::size_t voltageCount =
            std::min(json_array_size(voltagesJ), static_cast<std::size_t>(outputChannels));
        for (std::size_t channel = 0; channel < voltageCount; ++channel) {
            voltages[channel] =
                static_cast<float>(json_number_value(json_array_get(voltagesJ, channel)));
        }
    }

    pendingOutputVoltages_ = voltages;
    pendingOutputChannels_ = outputChannels;
    pendingOutputRestore_ = true;
    restorePendingOutput();
}

void Mem::onPortChange(const PortChangeEvent& event)
{
    if (pendingOutputRestore_ && event.connecting && event.type == Port::OUTPUT &&
        event.portId == OUT_OUTPUT) {
        restorePendingOutput();
        pendingOutputRestore_ = false;
    }
}

std::array<float, PORT_MAX_CHANNELS> Mem::readDataValues()
{
    std::array<float, PORT_MAX_CHANNELS> values{};
    inputs[DATA_INPUT].readVoltages(values.data());
    return values;
}

void Mem::writeFull(const float address)
{
    const auto values = readDataValues();
    const int channels = inputs[DATA_INPUT].getChannels();
    changeStorage([&](MemStorage& storage) { storage.writeFull(address, values, channels); });
}

void Mem::readFull(const float address)
{ applyMonoRead(storage_.readClosest(address)); }

bool Mem::processSyncedMonoTrigger(std::array<dsp::SchmittTrigger, PORT_MAX_CHANNELS>& triggers,
                                   const float triggerVoltage)
{
    const bool triggered = detectTrigger(triggers[0], triggerVoltage);
    for (int channel = 1; channel < PORT_MAX_CHANNELS; ++channel) {
        detectTrigger(triggers[static_cast<std::size_t>(channel)], triggerVoltage);
    }
    return triggered;
}

void Mem::handleWrites()
{
    const bool adoptWriteAddress = std::exchange(adoptWriteAddress_, false);
    if (!inputs[WRITE_TRIG_INPUT].isConnected()) {
        const float writeAddress = inputs[WRITE_ADDR_INPUT].getVoltage();
        if (!previousWriteAddressValid_ ||
            !MemStorage::equalAddress(writeAddress, previousWriteAddress_)) {
            if (!adoptWriteAddress) { writeFull(writeAddress); }
            previousWriteAddress_ = writeAddress;
            previousWriteAddressValid_ = true;
        }
        return;
    }

    const int triggerChannels = inputs[WRITE_TRIG_INPUT].getChannels();
    if (triggerChannels <= 1) {
        if (processSyncedMonoTrigger(polyWriteTriggers_, inputs[WRITE_TRIG_INPUT].getVoltage())) {
            writeFull(inputs[WRITE_ADDR_INPUT].getVoltage());
        }
        return;
    }

    const int clampedTriggerChannels = std::min(triggerChannels, PORT_MAX_CHANNELS);
    float writeAddress = 0.0F;
    int dataChannels = 0;
    bool writeInputsRead = false;
    for (int channel = 0; channel < clampedTriggerChannels; ++channel) {
        if (detectTrigger(polyWriteTriggers_[static_cast<std::size_t>(channel)],
                          inputs[WRITE_TRIG_INPUT].getPolyVoltage(channel))) {
            if (!writeInputsRead) {
                writeAddress = inputs[WRITE_ADDR_INPUT].getVoltage();
                dataChannels = inputs[DATA_INPUT].getChannels();
                writeInputsRead = true;
            }
            const float value =
                channel < dataChannels ? inputs[DATA_INPUT].getPolyVoltage(channel) : 0.0F;
            changeStorage(
                [&](MemStorage& storage) { storage.writeChannel(writeAddress, channel, value); });
        }
    }
}

void Mem::applyMonoRead(const MemReadResult& result)
{
    pendingOutputRestore_ = false;
    if (!result.hasSlot || result.channelCount <= 0) {
        outputs[OUT_OUTPUT].setChannels(1);
        outputs[OUT_OUTPUT].setVoltage(0.0F, 0);
        return;
    }

    outputs[OUT_OUTPUT].setChannels(result.channelCount);
    for (int channel = 0; channel < result.channelCount; ++channel) {
        outputs[OUT_OUTPUT].setVoltage(result.value(channel), channel);
    }
}

void Mem::applyPolyRead()
{
    const int triggerChannels = std::min(inputs[READ_TRIG_INPUT].getChannels(), PORT_MAX_CHANNELS);
    std::uint16_t triggeredMask = 0U;
    for (int channel = 0; channel < triggerChannels; ++channel) {
        if (detectTrigger(polyReadTriggers_[static_cast<std::size_t>(channel)],
                          inputs[READ_TRIG_INPUT].getPolyVoltage(channel))) {
            triggeredMask = static_cast<std::uint16_t>(triggeredMask | (1U << channel));
        }
    }

    if (triggeredMask == 0U) { return; }

    pendingOutputRestore_ = false;
    const MemReadResult result = storage_.readClosest(inputs[READ_ADDR_INPUT].getVoltage());
    int outputChannels = outputs[OUT_OUTPUT].getChannels();
    for (int channel = 0; channel < triggerChannels; ++channel) {
        if ((triggeredMask & (1U << channel)) != 0U) {
            outputChannels = std::max(outputChannels, channel + 1);
            outputs[OUT_OUTPUT].setVoltage(result.value(channel), channel);
        }
    }
    outputs[OUT_OUTPUT].setChannels(outputChannels);
}

void Mem::restorePendingOutput()
{
    outputs[OUT_OUTPUT].channels = static_cast<std::uint8_t>(pendingOutputChannels_);
    outputs[OUT_OUTPUT].writeVoltages(pendingOutputVoltages_.data());
}

void Mem::handleReads()
{
    if (!inputs[READ_TRIG_INPUT].isConnected()) {
        const float readAddress = inputs[READ_ADDR_INPUT].getVoltage();
        if (!previousReadAddressValid_ ||
            !MemStorage::equalAddress(readAddress, previousReadAddress_)) {
            readFull(readAddress);
            previousReadAddress_ = readAddress;
            previousReadAddressValid_ = true;
        }
        return;
    }

    const int triggerChannels = inputs[READ_TRIG_INPUT].getChannels();
    if (triggerChannels <= 1) {
        if (processSyncedMonoTrigger(polyReadTriggers_, inputs[READ_TRIG_INPUT].getVoltage())) {
            readFull(inputs[READ_ADDR_INPUT].getVoltage());
        }
        return;
    }

    applyPolyRead();
}

void Mem::process(const ProcessArgs&)
{
    if (inputs[RESET_INPUT].isConnected()) {
        if (detectTrigger(resetTrigger_, inputs[RESET_INPUT].getVoltage())) {
            changeStorage([](MemStorage& storage) { storage.reset(); });
            previousWriteAddress_ = inputs[WRITE_ADDR_INPUT].getVoltage();
            previousWriteAddressValid_ = true;
            previousReadAddressValid_ = false;
            if (inputs[WRITE_TRIG_INPUT].isConnected()) {
                const int triggerChannels = inputs[WRITE_TRIG_INPUT].getChannels();
                if (triggerChannels <= 1) {
                    processSyncedMonoTrigger(polyWriteTriggers_,
                                             inputs[WRITE_TRIG_INPUT].getVoltage());
                }
                else {
                    for (int channel = 0; channel < triggerChannels; ++channel) {
                        detectTrigger(polyWriteTriggers_[static_cast<std::size_t>(channel)],
                                      inputs[WRITE_TRIG_INPUT].getPolyVoltage(channel));
                    }
                }
            }
            handleReads();
            return;
        }
    }

    handleWrites();
    handleReads();
}
