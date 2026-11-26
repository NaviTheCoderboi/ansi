#ifndef ANSI_KITTY_KEYBOARD_HPP
#define ANSI_KITTY_KEYBOARD_HPP

#include <cstdint>

#include "ansi/csi.hpp"
#include "ansi/sink.hpp"

namespace ansi {

enum class KeyboardFlags : std::uint8_t {
    None = 0,
    Disambiguate = 1 << 0,
    EventTypes = 1 << 1,
    AlternateKeys = 1 << 2,
    AllKeys = 1 << 3,
    AssociatedText = 1 << 4,
};

constexpr KeyboardFlags operator|(KeyboardFlags a, KeyboardFlags b) noexcept {
    return static_cast<KeyboardFlags>(static_cast<std::uint8_t>(a) |
                                      static_cast<std::uint8_t>(b));
}

constexpr KeyboardFlags operator&(KeyboardFlags a, KeyboardFlags b) noexcept {
    return static_cast<KeyboardFlags>(static_cast<std::uint8_t>(a) &
                                      static_cast<std::uint8_t>(b));
}

constexpr KeyboardFlags operator~(KeyboardFlags a) noexcept {
    return static_cast<KeyboardFlags>(~static_cast<std::uint8_t>(a));
}

constexpr KeyboardFlags& operator|=(KeyboardFlags& a,
                                    KeyboardFlags b) noexcept {
    return a = a | b;
}

constexpr bool has(KeyboardFlags set, KeyboardFlags bit) noexcept {
    return (set & bit) != KeyboardFlags::None;
}

inline constexpr KeyboardFlags kAllKeyboardFlags =
    KeyboardFlags::Disambiguate | KeyboardFlags::EventTypes |
    KeyboardFlags::AlternateKeys | KeyboardFlags::AllKeys |
    KeyboardFlags::AssociatedText;

enum class KeyboardSetMode : std::uint8_t {
    Replace = 1,
    Or = 2,
    AndNot = 3,
};

template <Sink S>
void set_keyboard_flags(S& out, KeyboardFlags flags,
                        KeyboardSetMode mode = KeyboardSetMode::Replace) {
    out.write("\x1b[=");
    fmt::write_uint(out, static_cast<std::uint8_t>(flags));

    if (mode != KeyboardSetMode::Replace) {
        out.write(";");
        fmt::write_uint(out, static_cast<std::uint8_t>(mode));
    }

    out.write("u");
}

template <Sink S>
void push_keyboard_flags(S& out, KeyboardFlags flags = KeyboardFlags::None) {
    out.write("\x1b[>");

    if (flags != KeyboardFlags::None)
        fmt::write_uint(out, static_cast<std::uint8_t>(flags));

    out.write("u");
}

template <Sink S>
void pop_keyboard_flags(S& out, std::uint32_t count = 1) {
    out.write("\x1b[<");

    if (count > 1) fmt::write_uint(out, count);

    out.write("u");
}

template <Sink S>
void query_keyboard_flags(S& out) {
    out.write("\x1b[?u");
}

template <Sink S>
void enable_keyboard(S& out, KeyboardFlags flags = kAllKeyboardFlags) {
    set_keyboard_flags(out, flags);
}

template <Sink S>
void disable_keyboard(S& out) {
    set_keyboard_flags(out, KeyboardFlags::None);
}

template <Sink S>
class KeyboardGuard {
   public:
    explicit KeyboardGuard(S& out) : out_(&out) { push_keyboard_flags(out); }

    ~KeyboardGuard() {
        if (out_ != nullptr) pop_keyboard_flags(*out_);
    }

    KeyboardGuard(const KeyboardGuard&) = delete;
    KeyboardGuard& operator=(const KeyboardGuard&) = delete;

    KeyboardGuard(KeyboardGuard&& other) noexcept : out_(other.out_) {
        other.out_ = nullptr;
    }

    KeyboardGuard& operator=(KeyboardGuard&&) = delete;

    void set(KeyboardFlags flags,
             KeyboardSetMode mode = KeyboardSetMode::Replace) {
        if (out_ != nullptr) set_keyboard_flags(*out_, flags, mode);
    }

    void enable(KeyboardFlags flags = kAllKeyboardFlags) { set(flags); }

    void disable() { set(KeyboardFlags::None); }

   private:
    S* out_;
};

}  // namespace ansi

#endif  // ANSI_KITTY_KEYBOARD_HPP
