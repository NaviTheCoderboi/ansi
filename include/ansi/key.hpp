#ifndef ANSI_KEY_HPP
#define ANSI_KEY_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ansi/event.hpp"
#include "ansi/sink.hpp"
#include "ansi/utf8.hpp"

namespace ansi {

enum class KeyKind : std::uint8_t {
    Unicode = 0,
    Escape,
    Enter,
    Tab,
    Backspace,
    Insert,
    Delete,
    Left,
    Right,
    Up,
    Down,
    PageUp,
    PageDown,
    Home,
    End,
    CapsLock,
    ScrollLock,
    NumLock,
    PrintScreen,
    Pause,
    Menu,
    F1,
    F2,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    F10,
    F11,
    F12,
    F13,
    F14,
    F15,
    F16,
    F17,
    F18,
    F19,
    F20,
    F21,
    F22,
    F23,
    F24,
    F25,
    F26,
    F27,
    F28,
    F29,
    F30,
    F31,
    F32,
    F33,
    F34,
    F35,
    Kp0,
    Kp1,
    Kp2,
    Kp3,
    Kp4,
    Kp5,
    Kp6,
    Kp7,
    Kp8,
    Kp9,
    KpDecimal,
    KpDivide,
    KpMultiply,
    KpSubtract,
    KpAdd,
    KpEnter,
    KpEqual,
    KpSeparator,
    KpLeft,
    KpRight,
    KpUp,
    KpDown,
    KpPageUp,
    KpPageDown,
    KpHome,
    KpEnd,
    KpInsert,
    KpDelete,
    KpBegin,
    MediaPlay,
    MediaPause,
    MediaPlayPause,
    MediaReverse,
    MediaStop,
    MediaFastForward,
    MediaRewind,
    MediaTrackNext,
    MediaTrackPrevious,
    MediaRecord,
    LowerVolume,
    RaiseVolume,
    MuteVolume,
    LeftShift,
    LeftControl,
    LeftAlt,
    LeftSuper,
    LeftHyper,
    LeftMeta,
    RightShift,
    RightControl,
    RightAlt,
    RightSuper,
    RightHyper,
    RightMeta,
    IsoLevel3Shift,
    IsoLevel5Shift,
};

static_assert(static_cast<int>(KeyKind::F35) - static_cast<int>(KeyKind::F1) ==
              34);
static_assert(static_cast<int>(KeyKind::KpBegin) -
                  static_cast<int>(KeyKind::Kp0) ==
              28);
static_assert(static_cast<int>(KeyKind::IsoLevel5Shift) -
                  static_cast<int>(KeyKind::MediaPlay) ==
              26);

enum class KeyEventType : std::uint8_t {
    Press = 1,
    Repeat = 2,
    Release = 3,
};

enum class KeyModifier : std::uint16_t {
    None = 0,
    Shift = 1 << 0,
    Alt = 1 << 1,
    Ctrl = 1 << 2,
    Super = 1 << 3,
    Hyper = 1 << 4,
    Meta = 1 << 5,
    CapsLock = 1 << 6,
    NumLock = 1 << 7,
};

constexpr KeyModifier operator|(KeyModifier a, KeyModifier b) noexcept {
    return static_cast<KeyModifier>(static_cast<std::uint16_t>(a) |
                                    static_cast<std::uint16_t>(b));
}

constexpr KeyModifier operator&(KeyModifier a, KeyModifier b) noexcept {
    return static_cast<KeyModifier>(static_cast<std::uint16_t>(a) &
                                    static_cast<std::uint16_t>(b));
}

constexpr KeyModifier operator~(KeyModifier a) noexcept {
    return static_cast<KeyModifier>(~static_cast<std::uint16_t>(a));
}

constexpr KeyModifier& operator|=(KeyModifier& a, KeyModifier b) noexcept {
    return a = a | b;
}

constexpr bool has(KeyModifier set, KeyModifier bit) noexcept {
    return (set & bit) != KeyModifier::None;
}

struct Key {
    KeyKind kind = KeyKind::Unicode;
    std::uint32_t code = 0;
    std::uint32_t shifted_code = 0;
    std::uint32_t base_layout_code = 0;
    KeyModifier modifiers = KeyModifier::None;
    KeyEventType event = KeyEventType::Press;
    std::string text;

    [[nodiscard]] bool has(KeyModifier modifier) const noexcept {
        return ansi::has(modifiers, modifier);
    }

    [[nodiscard]] bool functional() const noexcept {
        return kind != KeyKind::Unicode;
    }

    friend bool operator==(const Key&, const Key&) = default;
};

namespace detail {

constexpr KeyKind key_kind_offset(KeyKind base, std::uint32_t offset) noexcept {
    return static_cast<KeyKind>(static_cast<std::uint8_t>(base) + offset);
}

constexpr std::optional<KeyKind> key_kind_from_pua(
    std::uint32_t code) noexcept {
    if (code == 57358) return KeyKind::CapsLock;
    if (code == 57359) return KeyKind::ScrollLock;
    if (code == 57360) return KeyKind::NumLock;
    if (code == 57361) return KeyKind::PrintScreen;
    if (code == 57362) return KeyKind::Pause;
    if (code == 57363) return KeyKind::Menu;

    if (code >= 57364 && code <= 57375)
        return key_kind_offset(KeyKind::F1, code - 57364);

    if (code >= 57376 && code <= 57398)
        return key_kind_offset(KeyKind::F13, code - 57376);

    if (code >= 57399 && code <= 57427)
        return key_kind_offset(KeyKind::Kp0, code - 57399);

    if (code >= 57428 && code <= 57454)
        return key_kind_offset(KeyKind::MediaPlay, code - 57428);

    return std::nullopt;
}

constexpr std::optional<KeyKind> key_kind_from_code(
    std::uint32_t code) noexcept {
    switch (code) {
        case 27:
            return KeyKind::Escape;
        case 13:
            return KeyKind::Enter;
        case 9:
            return KeyKind::Tab;
        case 127:
        case 8:
            return KeyKind::Backspace;
        default:
            return key_kind_from_pua(code);
    }
}

constexpr std::optional<KeyKind> key_kind_from_tilde(
    std::uint32_t number) noexcept {
    switch (number) {
        case 1:
        case 7:
            return KeyKind::Home;
        case 2:
            return KeyKind::Insert;
        case 3:
            return KeyKind::Delete;
        case 4:
        case 8:
            return KeyKind::End;
        case 5:
            return KeyKind::PageUp;
        case 6:
            return KeyKind::PageDown;
        case 11:
            return KeyKind::F1;
        case 12:
            return KeyKind::F2;
        case 13:
            return KeyKind::F3;
        case 14:
            return KeyKind::F4;
        case 15:
            return KeyKind::F5;
        case 17:
            return KeyKind::F6;
        case 18:
            return KeyKind::F7;
        case 19:
            return KeyKind::F8;
        case 20:
            return KeyKind::F9;
        case 21:
            return KeyKind::F10;
        case 23:
            return KeyKind::F11;
        case 24:
            return KeyKind::F12;
        case 29:
            return KeyKind::Menu;
        default:
            return std::nullopt;
    }
}

constexpr std::optional<KeyKind> key_kind_from_final(char final) noexcept {
    switch (final) {
        case 'A':
            return KeyKind::Up;
        case 'B':
            return KeyKind::Down;
        case 'C':
            return KeyKind::Right;
        case 'D':
            return KeyKind::Left;
        case 'H':
            return KeyKind::Home;
        case 'F':
            return KeyKind::End;
        case 'P':
            return KeyKind::F1;
        case 'Q':
            return KeyKind::F2;
        case 'R':
            return KeyKind::F3;
        case 'S':
            return KeyKind::F4;
        case 'Z':
            return KeyKind::Tab;
        default:
            return std::nullopt;
    }
}

constexpr std::size_t param_group_end(const CsiParams& params,
                                      std::size_t start) noexcept {
    std::size_t end = start + 1;

    while (end < params.size() && params.colon_before(end)) ++end;

    return end;
}

constexpr KeyModifier decode_modifiers(std::uint32_t raw) noexcept {
    const std::uint32_t bits = raw > 0 ? raw - 1 : 0;

    return static_cast<KeyModifier>(bits & 0xFFu);
}

constexpr KeyModifier decode_legacy_modifiers(std::uint32_t raw) noexcept {
    const std::uint32_t bits = raw > 0 ? raw - 1 : 0;
    KeyModifier modifiers = KeyModifier::None;

    if (bits & 1u) modifiers |= KeyModifier::Shift;
    if (bits & 2u) modifiers |= KeyModifier::Alt;
    if (bits & 4u) modifiers |= KeyModifier::Ctrl;
    if (bits & 8u) modifiers |= KeyModifier::Meta;

    return modifiers;
}

constexpr KeyEventType decode_event_type(std::uint32_t raw) noexcept {
    switch (raw) {
        case 2:
            return KeyEventType::Repeat;
        case 3:
            return KeyEventType::Release;
        default:
            return KeyEventType::Press;
    }
}

inline void append_text_codepoint(std::string& text, std::uint32_t code) {
    if (code == 0 || code < 0x20 || (code >= 0x7F && code <= 0x9F)) return;

    StringSink sink;
    (void)encode(static_cast<char32_t>(code), sink);
    text.append(sink.buf);
}

inline std::optional<Key> decode_kitty_key(const Csi& csi) {
    if (csi.private_marker != 0) return std::nullopt;
    if (!csi.intermediates.view().empty()) return std::nullopt;
    if (csi.params.empty()) return std::nullopt;

    const auto& params = csi.params;
    const std::size_t first_end = param_group_end(params, 0);

    Key key;
    key.code = params[0];
    if (first_end > 1) key.shifted_code = params[1];
    if (first_end > 2) key.base_layout_code = params[2];

    std::size_t text_start = first_end;

    if (first_end < params.size()) {
        const std::size_t second_end = param_group_end(params, first_end);

        key.modifiers = decode_modifiers(params[first_end]);
        if (second_end > first_end + 1)
            key.event = decode_event_type(params[first_end + 1]);

        text_start = second_end;
    }

    for (std::size_t i = text_start; i < params.size(); ++i)
        append_text_codepoint(key.text, params[i]);

    if (const auto kind = key_kind_from_code(key.code)) key.kind = *kind;

    return key;
}

inline std::optional<Key> decode_legacy_key(const Csi& csi) {
    if (csi.private_marker != 0) return std::nullopt;
    if (!csi.intermediates.view().empty()) return std::nullopt;

    const auto& params = csi.params;

    if (csi.final == '~') {
        if (params.empty()) return std::nullopt;

        const auto kind = key_kind_from_tilde(params[0]);
        if (!kind) return std::nullopt;

        Key key;
        key.kind = *kind;

        if (params.size() >= 2) {
            key.modifiers = decode_legacy_modifiers(params[1]);

            if (params.size() >= 3 && params.colon_before(2))
                key.event = decode_event_type(params[2]);
        }

        return key;
    }

    const auto kind = key_kind_from_final(csi.final);
    if (!kind) return std::nullopt;

    Key key;
    key.kind = *kind;

    if (csi.final == 'Z') key.modifiers |= KeyModifier::Shift;

    if (params.size() == 1) {
        key.modifiers |= decode_legacy_modifiers(params[0]);
    } else if (params.size() >= 2) {
        key.modifiers |= decode_legacy_modifiers(params[1]);

        if (params.size() >= 3 && params.colon_before(2))
            key.event = decode_event_type(params[2]);
    }

    return key;
}

inline std::optional<Key> decode_ss3_key(const Ss3& ss3) {
    const auto kind = key_kind_from_final(ss3.final);
    if (!kind) return std::nullopt;

    Key key;
    key.kind = *kind;

    if (ss3.final == 'Z') key.modifiers |= KeyModifier::Shift;

    return key;
}

inline void decode_print(std::string_view text, std::vector<Key>& out) {
    while (!text.empty()) {
        const Utf8Decoded decoded = decode(text);
        if (decoded.len == 0) break;

        if (decoded.ok()) {
            Key key;
            key.kind = KeyKind::Unicode;
            key.code = static_cast<std::uint32_t>(decoded.cp);
            key.text.assign(text.substr(0, decoded.len));

            out.push_back(std::move(key));
        }

        text.remove_prefix(decoded.len);
    }
}

inline std::optional<Key> decode_alt_key(const Esc& esc) {
    if (esc.intermediates.count != 0) return std::nullopt;

    const auto final = static_cast<unsigned char>(esc.final);
    if (final < 0x20 || final == 0x7F) return std::nullopt;

    Key key;
    key.kind = KeyKind::Unicode;
    key.code = final;
    key.modifiers = KeyModifier::Alt;
    key.text.assign(1, esc.final);

    return key;
}

inline std::optional<Key> decode_control_key(std::uint8_t c) {
    Key key;

    switch (c) {
        case 0x0D:
        case 0x0A:
            key.kind = KeyKind::Enter;
            return key;
        case 0x09:
            key.kind = KeyKind::Tab;
            return key;
        case 0x7F:
        case 0x08:
            key.kind = KeyKind::Backspace;
            return key;
        case 0x1B:
            key.kind = KeyKind::Escape;
            return key;
        case 0x00:
            key.code = ' ';
            key.modifiers = KeyModifier::Ctrl;
            return key;
        case 0x1C:
            key.code = '\\';
            key.modifiers = KeyModifier::Ctrl;
            return key;
        case 0x1D:
            key.code = ']';
            key.modifiers = KeyModifier::Ctrl;
            return key;
        case 0x1E:
            key.code = '^';
            key.modifiers = KeyModifier::Ctrl;
            return key;
        case 0x1F:
            key.code = '_';
            key.modifiers = KeyModifier::Ctrl;
            return key;
        default:
            if (c >= 0x01 && c <= 0x1A) {
                key.code = static_cast<std::uint32_t>('a' + (c - 1));
                key.modifiers = KeyModifier::Ctrl;

                return key;
            }

            return std::nullopt;
    }
}

}  // namespace detail

class KeyDecoder {
   public:
    void feed(const Event& event, std::vector<Key>& out) {
        if (const auto* print = std::get_if<Print>(&event)) {
            detail::decode_print(print->text, out);
            return;
        }

        if (const auto* csi = std::get_if<Csi>(&event)) {
            if (csi->final == 'u') {
                if (auto key = detail::decode_kitty_key(*csi))
                    out.push_back(std::move(*key));
            } else if (auto key = detail::decode_legacy_key(*csi)) {
                out.push_back(std::move(*key));
            }

            return;
        }

        if (const auto* ss3 = std::get_if<Ss3>(&event)) {
            if (auto key = detail::decode_ss3_key(*ss3))
                out.push_back(std::move(*key));

            return;
        }

        if (const auto* esc = std::get_if<Esc>(&event)) {
            if (auto key = detail::decode_alt_key(*esc))
                out.push_back(std::move(*key));

            return;
        }

        if (const auto* execute = std::get_if<Execute>(&event)) {
            if (auto key = detail::decode_control_key(execute->c0))
                out.push_back(std::move(*key));

            return;
        }
    }

    std::optional<Key> feed(const Event& event) {
        std::vector<Key> keys;
        feed(event, keys);

        if (keys.empty()) return std::nullopt;

        return std::move(keys.front());
    }

    void reset() noexcept {}
};

}  // namespace ansi

#endif  // ANSI_KEY_HPP
