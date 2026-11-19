#ifndef ANSI_EVENT_HPP
#define ANSI_EVENT_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>

namespace ansi {

inline constexpr std::size_t kMaxParams = 16;
inline constexpr std::size_t kMaxIntermediates = 2;

struct CsiParams {
    std::array<std::uint32_t, kMaxParams> values{};
    std::uint8_t count = 0;
    std::uint16_t colon_mask = 0;

    [[nodiscard]] constexpr std::size_t size() const noexcept { return count; }

    [[nodiscard]] constexpr bool empty() const noexcept { return count == 0; }

    [[nodiscard]] constexpr std::uint32_t operator[](
        std::size_t i) const noexcept {
        return i < count ? values[i] : 0;
    }

    [[nodiscard]] constexpr std::uint32_t get(
        std::size_t i, std::uint32_t fallback) const noexcept {
        return (i < count && values[i] != 0) ? values[i] : fallback;
    }

    [[nodiscard]] constexpr bool colon_before(std::size_t i) const noexcept {
        return i < kMaxParams && ((colon_mask >> i) & 1u) != 0;
    }

    friend constexpr bool operator==(const CsiParams& a,
                                     const CsiParams& b) noexcept {
        if (a.count != b.count || a.colon_mask != b.colon_mask) return false;

        for (std::size_t i = 0; i < a.count; ++i)
            if (a.values[i] != b.values[i]) return false;

        return true;
    }
};

struct Intermediates {
    std::array<char, kMaxIntermediates> bytes{};
    std::uint8_t count = 0;

    [[nodiscard]] constexpr std::string_view view() const noexcept {
        return {bytes.data(), count};
    }

    friend constexpr bool operator==(const Intermediates& a,
                                     const Intermediates& b) noexcept {
        return a.view() == b.view();
    }
};

struct Print {
    std::string_view text;

    friend constexpr bool operator==(const Print&, const Print&) = default;
};

struct Execute {
    std::uint8_t c0;

    friend constexpr bool operator==(const Execute&, const Execute&) = default;
};

struct Csi {
    CsiParams params;
    Intermediates intermediates;

    char private_marker = 0;
    char final = 0;

    friend constexpr bool operator==(const Csi&, const Csi&) = default;
};

struct Esc {
    Intermediates intermediates;
    char final = 0;

    friend constexpr bool operator==(const Esc&, const Esc&) = default;
};

struct Osc {
    std::string_view payload;

    friend constexpr bool operator==(const Osc&, const Osc&) = default;
};

struct Dcs {
    CsiParams params;
    Intermediates intermediates;

    char private_marker = 0;
    char final = 0;
    std::string_view payload;

    friend constexpr bool operator==(const Dcs&, const Dcs&) = default;
};

struct Ss3 {
    char final = 0;

    friend constexpr bool operator==(const Ss3&, const Ss3&) = default;
};

using Event = std::variant<Print, Execute, Csi, Esc, Osc, Dcs, Ss3>;

};  // namespace ansi

#endif  // ANSI_EVENT_HPP