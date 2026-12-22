#pragma once

#include <bit>
#include <cstdint>

namespace helper {

class VoiceMask final {
   public:
    class Iterator final {
       public:
        constexpr explicit Iterator(std::uint16_t bits) noexcept : bits_(bits) {}

        [[nodiscard]] constexpr int operator*() const noexcept
        { return std::countr_zero(bits_); }

        constexpr Iterator& operator++() noexcept
        {
            bits_ = static_cast<std::uint16_t>(bits_ & (bits_ - 1U));
            return *this;
        }

        [[nodiscard]] constexpr bool operator==(const Iterator&) const noexcept = default;

       private:
        std::uint16_t bits_;
    };

    constexpr VoiceMask() noexcept = default;

    [[nodiscard]] static constexpr VoiceMask of(int voice) noexcept
    { return VoiceMask{static_cast<std::uint16_t>(1U << voice)}; }

    [[nodiscard]] static constexpr VoiceMask first(int voices) noexcept
    { return VoiceMask{static_cast<std::uint16_t>((1U << voices) - 1U)}; }

    [[nodiscard]] constexpr bool has(int voice) const noexcept
    { return (bits_ & (1U << voice)) != 0; }

    [[nodiscard]] constexpr bool any() const noexcept
    { return bits_ != 0; }

    [[nodiscard]] constexpr bool none() const noexcept
    { return bits_ == 0; }

    [[nodiscard]] constexpr bool operator==(const VoiceMask&) const noexcept = default;

    [[nodiscard]] constexpr VoiceMask operator|(VoiceMask other) const noexcept
    { return VoiceMask{static_cast<std::uint16_t>(bits_ | other.bits_)}; }

    [[nodiscard]] constexpr VoiceMask operator&(VoiceMask other) const noexcept
    { return VoiceMask{static_cast<std::uint16_t>(bits_ & other.bits_)}; }

    [[nodiscard]] constexpr VoiceMask operator^(VoiceMask other) const noexcept
    { return VoiceMask{static_cast<std::uint16_t>(bits_ ^ other.bits_)}; }

    [[nodiscard]] constexpr VoiceMask operator~() const noexcept
    { return VoiceMask{static_cast<std::uint16_t>(~bits_)}; }

    constexpr VoiceMask& operator|=(VoiceMask other) noexcept
    { return *this = *this | other; }

    constexpr VoiceMask& operator&=(VoiceMask other) noexcept
    { return *this = *this & other; }

    [[nodiscard]] constexpr VoiceMask without(VoiceMask other) const noexcept
    { return *this & ~other; }

    [[nodiscard]] constexpr Iterator begin() const noexcept
    { return Iterator{bits_}; }

    [[nodiscard]] constexpr Iterator end() const noexcept
    { return Iterator{0}; }

    [[nodiscard]] constexpr std::uint16_t bits() const noexcept
    { return bits_; }
    [[nodiscard]] static constexpr VoiceMask fromBits(std::uint16_t bits) noexcept
    { return VoiceMask{bits}; }

   private:
    constexpr explicit VoiceMask(std::uint16_t bits) noexcept : bits_(bits) {}

    std::uint16_t bits_ = 0;
};

}  // namespace helper
