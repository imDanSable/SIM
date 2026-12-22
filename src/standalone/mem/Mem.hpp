#pragma once

#include "../../helpers/SchmittLevels.hpp"
#include "../../plugin.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <limits>

struct MemReadResult {
    bool hasSlot = false;
    float address = 0.0F;
    std::array<float, PORT_MAX_CHANNELS> values{};
    std::uint16_t validMask = 0U;
    int channelCount = 0;

    bool hasChannel(int channel) const;
    float value(int channel) const;
};

struct MemStorage {
    static constexpr int kAddressCapacity = 64;
    static_assert(PORT_MAX_CHANNELS <= std::numeric_limits<std::uint16_t>::digits);

    struct Slot {
        float address = 0.0F;
        std::array<float, PORT_MAX_CHANNELS> values{};
        std::uint16_t validMask = 0U;
        int channelCount = 0;
    };

    std::array<Slot, kAddressCapacity> slots{};
    int slotCount = 0;
    bool readCacheValid = false;
    float cachedReadAddress = 0.0F;
    int cachedReadIndex = -1;

    static bool equalAddress(float lhs, float rhs);
    int size() const;
    float addressAt(int index) const;
    void writeFull(float address,
                   const std::array<float, PORT_MAX_CHANNELS>& values,
                   int channelCount);
    void writeChannel(float address, int channel, float value);
    void reset();
    MemReadResult readClosest(float address);
    json_t* toJson() const;
    void fromJson(json_t* rootJ);

   private:
    static std::uint16_t makeValidMask(int channelCount);
    static Slot makeFullSlot(float address,
                             const std::array<float, PORT_MAX_CHANNELS>& values,
                             int channelCount);
    int ensureSlot(float address);
    bool cachedIndexStillNearest(float address) const;
    int lowerBound(float address) const;
    int exactIndex(float address) const;
    int removeEqualAddresses(float address);
    int nearestIndex(float address) const;
    void removeIndex(int index);
    void insertSlot(const Slot& slot);
    MemReadResult readSlot(int index) const;
};

struct Mem : Module {
    enum ParamId { PARAMS_LEN };
    enum InputId {
        RESET_INPUT,
        WRITE_ADDR_INPUT,
        DATA_INPUT,
        WRITE_TRIG_INPUT,
        READ_ADDR_INPUT,
        READ_TRIG_INPUT,
        INPUTS_LEN
    };
    enum OutputId { OUT_OUTPUT, OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };

    Mem();
    json_t* dataToJson() override;
    void dataFromJson(json_t* rootJ) override;
    void onPortChange(const PortChangeEvent& event) override;
    void process(const ProcessArgs& args) override;

   private:
    MemStorage storage_;
    std::atomic<unsigned> storageVersion_{0U};
    dsp::SchmittTrigger resetTrigger_;
    std::array<dsp::SchmittTrigger, PORT_MAX_CHANNELS> polyWriteTriggers_;
    std::array<dsp::SchmittTrigger, PORT_MAX_CHANNELS> polyReadTriggers_;
    float previousWriteAddress_ = 0.0F;
    bool previousWriteAddressValid_ = false;
    bool adoptWriteAddress_ = false;
    float previousReadAddress_ = 0.0F;
    bool previousReadAddressValid_ = false;
    std::array<float, PORT_MAX_CHANNELS> pendingOutputVoltages_{};
    int pendingOutputChannels_ = 1;
    bool pendingOutputRestore_ = false;

    template <typename Change>
    void changeStorage(Change change)
    {
        const unsigned version = storageVersion_.load(std::memory_order_relaxed);
        storageVersion_.store(version + 1U, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        change(storage_);
        storageVersion_.store(version + 2U, std::memory_order_release);
    }
    std::array<float, PORT_MAX_CHANNELS> readDataValues();
    void writeFull(float address);
    void readFull(float address);
    static bool detectTrigger(dsp::SchmittTrigger& trigger, float voltage) noexcept
    { return trigger.process(voltage, helper::kSchmittLow, helper::kSchmittHigh); }

    static bool processSyncedMonoTrigger(
        std::array<dsp::SchmittTrigger, PORT_MAX_CHANNELS>& triggers,
        float triggerVoltage);
    void handleWrites();
    void applyMonoRead(const MemReadResult& result);
    void applyPolyRead();
    void restorePendingOutput();
    void handleReads();
};
