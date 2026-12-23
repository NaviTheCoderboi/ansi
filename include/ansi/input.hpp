#ifndef ANSI_INPUT_HPP
#define ANSI_INPUT_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "ansi/describe.hpp"
#include "ansi/event.hpp"
#include "ansi/key.hpp"
#include "ansi/parser.hpp"
#include "ansi/query.hpp"

namespace ansi {

enum class MouseButton : std::uint8_t {
    None,
    Left,
    Middle,
    Right,
    WheelUp,
    WheelDown,
    WheelLeft,
    WheelRight,
    Button8,
    Button9,
    Button10,
    Button11,
};

enum class MouseAction : std::uint8_t {
    Press,
    Release,
    Motion,
    Wheel,
};

enum class MouseModifier : std::uint8_t {
    None = 0,
    Shift = 1 << 0,
    Alt = 1 << 1,
    Ctrl = 1 << 2,
};

constexpr MouseModifier operator|(MouseModifier a, MouseModifier b) noexcept {
    return static_cast<MouseModifier>(static_cast<std::uint8_t>(a) |
                                      static_cast<std::uint8_t>(b));
}

constexpr MouseModifier operator&(MouseModifier a, MouseModifier b) noexcept {
    return static_cast<MouseModifier>(static_cast<std::uint8_t>(a) &
                                      static_cast<std::uint8_t>(b));
}

constexpr MouseModifier& operator|=(MouseModifier& a,
                                    MouseModifier b) noexcept {
    return a = a | b;
}

constexpr bool has(MouseModifier set, MouseModifier bit) noexcept {
    return (set & bit) != MouseModifier::None;
}

struct Mouse {
    MouseButton button = MouseButton::None;
    MouseAction action = MouseAction::Press;
    MouseModifier modifiers = MouseModifier::None;

    std::uint32_t x = 0;
    std::uint32_t y = 0;

    friend constexpr bool operator==(const Mouse&, const Mouse&) = default;
};

enum class PastePhase : std::uint8_t {
    Start,
    End,
};

struct Paste {
    PastePhase phase = PastePhase::Start;

    std::string text;

    friend constexpr bool operator==(const Paste&, const Paste&) = default;
};

struct Focus {
    bool focused = false;

    friend constexpr bool operator==(const Focus&, const Focus&) = default;
};

struct UnknownInput {
    std::string description;

    friend constexpr bool operator==(const UnknownInput&,
                                     const UnknownInput&) = default;
};

using InputEvent =
    std::variant<Key, Mouse, Paste, Focus, QueryReply, UnknownInput>;

namespace detail {

inline std::optional<Mouse> decode_mouse(const Csi& csi) {
    if (csi.private_marker != '<') return std::nullopt;
    if (!csi.intermediates.view().empty()) return std::nullopt;
    if (csi.final != 'M' && csi.final != 'm') return std::nullopt;
    if (csi.params.size() < 3) return std::nullopt;

    const std::uint32_t b = csi.params[0];
    const std::uint32_t low = b & 0x3u;

    Mouse mouse;
    mouse.x = csi.params[1];
    mouse.y = csi.params[2];

    if (b & 4u) mouse.modifiers |= MouseModifier::Shift;
    if (b & 8u) mouse.modifiers |= MouseModifier::Alt;
    if (b & 16u) mouse.modifiers |= MouseModifier::Ctrl;

    if (b & 64u) {
        switch (low) {
            case 0:
                mouse.button = MouseButton::WheelUp;
                break;
            case 1:
                mouse.button = MouseButton::WheelDown;
                break;
            case 2:
                mouse.button = MouseButton::WheelLeft;
                break;
            default:
                mouse.button = MouseButton::WheelRight;
                break;
        }

        mouse.action = MouseAction::Wheel;

        return mouse;
    }

    if (b & 128u) {
        switch (low) {
            case 0:
                mouse.button = MouseButton::Button8;
                break;
            case 1:
                mouse.button = MouseButton::Button9;
                break;
            case 2:
                mouse.button = MouseButton::Button10;
                break;
            default:
                mouse.button = MouseButton::Button11;
                break;
        }
    } else {
        switch (low) {
            case 0:
                mouse.button = MouseButton::Left;
                break;
            case 1:
                mouse.button = MouseButton::Middle;
                break;
            case 2:
                mouse.button = MouseButton::Right;
                break;
            default:
                mouse.button = MouseButton::None;
                break;
        }
    }

    if (csi.final == 'm')
        mouse.action = MouseAction::Release;
    else if (b & 32u)
        mouse.action = MouseAction::Motion;
    else
        mouse.action = MouseAction::Press;

    return mouse;
}

}  // namespace detail

class InputDecoder {
   public:
    InputDecoder() = default;

    InputDecoder(const InputDecoder&) = delete;
    InputDecoder& operator=(const InputDecoder&) = delete;
    InputDecoder(InputDecoder&&) = delete;
    InputDecoder& operator=(InputDecoder&&) = delete;

    std::vector<InputEvent> feed(std::string_view bytes) {
        events_.clear();
        parser_.feed(bytes);

        return std::move(events_);
    }

    void reset() {
        parser_.reset();
        keys_.reset();
        events_.clear();
        key_scratch_.clear();
        paste_buffer_.clear();
        pasting_ = false;
    }

    [[nodiscard]] bool pasting() const noexcept { return pasting_; }

    [[nodiscard]] bool pending() const noexcept { return parser_.pending(); }

    [[nodiscard]] bool mid_sequence() const noexcept {
        return parser_.mid_sequence();
    }

    [[nodiscard]] bool mid_escape() const noexcept {
        return parser_.mid_escape();
    }

   private:
    struct Handler {
        InputDecoder* self = nullptr;

        void operator()(const Event& event) { self->handle(event); }
    };

    template <class T>
    void push(T&& value) {
        events_.emplace_back(std::forward<T>(value));
    }

    void push_unknown(const Event& event) {
        push(UnknownInput{describe(event)});
    }

    bool feed_keys(const Event& event) {
        key_scratch_.clear();
        keys_.feed(event, key_scratch_);

        if (key_scratch_.empty()) return false;

        for (auto& key : key_scratch_) push(std::move(key));

        key_scratch_.clear();

        return true;
    }

    bool handle_paste(const Csi& csi) {
        if (csi.private_marker != 0) return false;
        if (!csi.intermediates.view().empty()) return false;
        if (csi.final != '~') return false;
        if (csi.params.size() != 1) return false;

        switch (csi.params[0]) {
            case 200:
                pasting_ = true;
                paste_buffer_.clear();
                push(Paste{PastePhase::Start, {}});

                return true;
            case 201: {
                Paste paste;
                paste.phase = PastePhase::End;
                paste.text = std::move(paste_buffer_);

                paste_buffer_.clear();
                pasting_ = false;
                push(std::move(paste));

                return true;
            }
            default:
                return false;
        }
    }

    bool handle_focus(const Csi& csi) {
        if (csi.private_marker != 0) return false;
        if (!csi.params.empty()) return false;
        if (!csi.intermediates.view().empty()) return false;

        if (csi.final == 'I') {
            push(Focus{true});

            return true;
        }

        if (csi.final == 'O') {
            push(Focus{false});

            return true;
        }

        return false;
    }

    void handle(const Event& event) {
        if (const auto* print = std::get_if<Print>(&event)) {
            if (pasting_) {
                paste_buffer_.append(print->text);

                return;
            }

            (void)feed_keys(event);

            return;
        }

        if (const auto* execute = std::get_if<Execute>(&event)) {
            if (pasting_) {
                paste_buffer_.push_back(static_cast<char>(execute->c0));

                return;
            }

            if (feed_keys(event)) return;

            push_unknown(event);

            return;
        }

        if (const auto* csi = std::get_if<Csi>(&event)) {
            if (handle_paste(*csi)) return;
            if (handle_focus(*csi)) return;

            if (auto mouse = detail::decode_mouse(*csi)) {
                push(std::move(*mouse));

                return;
            }

            if (auto reply = decode_query_reply(event)) {
                push(std::move(*reply));

                return;
            }

            if (feed_keys(event)) return;

            push_unknown(event);

            return;
        }

        if (auto reply = decode_query_reply(event)) {
            push(std::move(*reply));

            return;
        }

        if (feed_keys(event)) return;

        push_unknown(event);
    }

    Handler handler_{this};
    InputParser<Handler> parser_{handler_};

    KeyDecoder keys_;
    std::vector<InputEvent> events_;
    std::vector<Key> key_scratch_;
    std::string paste_buffer_;
    bool pasting_ = false;
};

}  // namespace ansi

#endif  // ANSI_INPUT_HPP
