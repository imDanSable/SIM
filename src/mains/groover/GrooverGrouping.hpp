#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace groover {

inline constexpr int kMaxBarPulses = 16 * 4;
inline constexpr int kMaxBarNodes = 2 * kMaxBarPulses - 1;

struct Grouping;

class ScampBar {
   public:
    [[nodiscard]] int pulses() const
    { return pulses_; }
    bool operator==(const ScampBar&) const = default;

    template <typename Fn>
    void forEachGroupSize(Fn fn) const
    {
        for (const int size : nodes_) {
            if (size == 0) { break; }
            if (size > 0) { fn(size); }
        }
    }

   private:
    std::uint8_t pulses_ = 0;
    std::array<std::int8_t, kMaxBarNodes> nodes_{};
    friend std::optional<Grouping> parseGrouping(std::string_view text);
    friend struct Tree;
};
static_assert(sizeof(ScampBar) == 128);

struct Grouping {
    std::string text;
    ScampBar bar;
    bool operator==(const Grouping&) const = default;
};

[[nodiscard]] std::optional<Grouping> parseGrouping(std::string_view text);

struct GroupingSuggestion {
    const char* text;
    const char* names;
    const char* origin;
};

[[nodiscard]] std::vector<GroupingSuggestion> groupingSuggestions(int pulses);

struct GroupingPick {
    std::string text;
    std::vector<std::string> origins;

    [[nodiscard]] float height(float row, float separator) const
    {
        return row * (1.0F + static_cast<float>(origins.size())) +
               (origins.empty() ? 0.0F : separator);
    }
};

struct GroupingDraft {
    std::string prefix;
    std::vector<int> groups;
    int remaining = 0;
    std::string hint;
    std::vector<GroupingPick> picks;
    std::optional<Grouping> preview;
    bool valid = false;

    [[nodiscard]] bool hasBar() const
    { return remaining > 0 || (remaining == 0 && !groups.empty()); }
    [[nodiscard]] float firstPick(float row) const
    { return (hasBar() ? row : 0.0F) + (hint.empty() ? 0.0F : row); }
    [[nodiscard]] std::string keyHint() const;
    [[nodiscard]] std::size_t highlighted() const
    { return selection_.value_or(!picks.empty() && picks.front().text.empty() ? 1 : 0); }
    [[nodiscard]] std::optional<std::size_t> pickAt(float y, float row, float separator) const;
    void moveHighlight(bool up);
    [[nodiscard]] std::string_view submission(std::string_view typed) const;
    [[nodiscard]] std::string_view completion(std::size_t index) const;

   private:
    std::optional<std::size_t> selection_;
};

[[nodiscard]] GroupingDraft suggestGrouping(std::string_view text, int pulses);

[[nodiscard]] GroupingDraft draftGrouping(std::string_view text,
                                          std::string_view saved,
                                          int pulses,
                                          std::string barlow);

}  // namespace groover
