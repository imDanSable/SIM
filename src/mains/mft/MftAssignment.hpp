#pragma once

#include <atomic>
#include <cstdint>
#include <optional>
#include <string>

namespace rack::engine {
struct ParamHandle;
struct ParamQuantity;
}  // namespace rack::engine

class MftAssignment {
   public:
    enum class Result { Assigned, Conflict, InvalidTarget };

    ~MftAssignment();

    [[nodiscard]] Result learn(int64_t moduleId,
                               int paramId,
                               bool takeOver = false,
                               std::string label = {});
    void clear();

    const rack::engine::ParamHandle* liveHandle() const;

    std::optional<float> read() const;
    void write(float scaled) const;

   private:
    friend class Mft;
    rack::engine::ParamQuantity* target() const;

    std::atomic<rack::engine::ParamHandle*> handle_{nullptr};
};
