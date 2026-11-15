#ifndef ANSI_MODE_HPP
#define ANSI_MODE_HPP

#include <cstdint>
#include <utility>
#include <vector>

#include "ansi/csi.hpp"

namespace ansi {

namespace detail {

template <Sink S>
void set_private_mode(S& out, std::uint64_t mode, bool enabled) {
    out.write("\x1b[?");

    fmt::write_uint(out, mode);

    const char final = enabled ? 'h' : 'l';
    out.write({&final, 1});
}

}  // namespace detail

template <Sink S>
void alt_screen(S& out, bool enabled) {
    detail::set_private_mode(out, 1049, enabled);
}

template <Sink S>
void cursor_visible(S& out, bool visible) {
    detail::set_private_mode(out, 25, visible);
}

template <Sink S>
void bracketed_paste(S& out, bool enabled) {
    detail::set_private_mode(out, 2004, enabled);
}

template <Sink S>
void focus_events(S& out, bool enabled) {
    detail::set_private_mode(out, 1004, enabled);
}

template <Sink S>
void synchronized_output(S& out, bool enabled) {
    detail::set_private_mode(out, 2026, enabled);
}

template <Sink S>
void grapheme_clustering(S& out, bool enabled) {
    detail::set_private_mode(out, 2027, enabled);
}

template <Sink S>
void application_cursor_keys(S& out, bool enabled) {
    detail::set_private_mode(out, 1, enabled);
}

template <Sink S>
void line_wrap(S& out, bool enabled) {
    detail::set_private_mode(out, 7, enabled);
}

template <Sink S>
void mouse_sgr(S& out, bool enabled) {
    detail::set_private_mode(out, 1006, enabled);
}

template <Sink S>
void mouse_utf8(S& out, bool enabled) {
    detail::set_private_mode(out, 1005, enabled);
}

template <Sink S>
void application_keypad(S& out, bool enabled) {
    out.write(enabled ? "\x1b=" : "\x1b>");
}

enum class MouseMode : std::uint8_t {
    Off,
    Click,
    Drag,
    Motion,
};

template <Sink S>
void mouse(S& out, MouseMode mode) {
    detail::set_private_mode(out, 1000, false);
    detail::set_private_mode(out, 1002, false);
    detail::set_private_mode(out, 1003, false);

    switch (mode) {
        case MouseMode::Off:
            break;
        case MouseMode::Click:
            detail::set_private_mode(out, 1000, true);
            break;
        case MouseMode::Drag:
            detail::set_private_mode(out, 1002, true);
            break;
        case MouseMode::Motion:
            detail::set_private_mode(out, 1003, true);
            break;
    }
}

template <Sink S>
class ModeGuard {
   public:
    explicit ModeGuard(S& out) noexcept : out_(&out) {}

    ~ModeGuard() { restore(); }

    ModeGuard(const ModeGuard&) = delete;
    ModeGuard& operator=(const ModeGuard&) = delete;

    ModeGuard(ModeGuard&& other) noexcept
        : out_(other.out_), restore_(std::move(other.restore_)) {
        other.out_ = nullptr;
    }

    ModeGuard& operator=(ModeGuard&&) = delete;

    void alt_screen(bool enabled) { set(1049, enabled); }
    void cursor_visible(bool visible) { set(25, visible); }
    void bracketed_paste(bool enabled) { set(2004, enabled); }
    void focus_events(bool enabled) { set(1004, enabled); }
    void synchronized_output(bool enabled) { set(2026, enabled); }
    void grapheme_clustering(bool enabled) { set(2027, enabled); }
    void application_cursor_keys(bool enabled) { set(1, enabled); }
    void line_wrap(bool enabled) { set(7, enabled); }
    void mouse_sgr(bool enabled) { set(1006, enabled); }
    void mouse_utf8(bool enabled) { set(1005, enabled); }

    void enable(std::uint16_t mode) { set(mode, true); }
    void disable(std::uint16_t mode) { set(mode, false); }

    void mouse(MouseMode mode) {
        if (out_ == nullptr) return;

        detail::set_private_mode(*out_, 1000, false);
        detail::set_private_mode(*out_, 1002, false);
        detail::set_private_mode(*out_, 1003, false);

        switch (mode) {
            case MouseMode::Off:
                break;
            case MouseMode::Click:
                detail::set_private_mode(*out_, 1000, true);
                break;
            case MouseMode::Drag:
                detail::set_private_mode(*out_, 1002, true);
                break;
            case MouseMode::Motion:
                detail::set_private_mode(*out_, 1003, true);
                break;
        }

        record(1000, false);
        record(1002, false);
        record(1003, false);
    }

    void restore() {
        if (out_ == nullptr) return;

        for (auto it = restore_.rbegin(); it != restore_.rend(); ++it)
            detail::set_private_mode(*out_, it->mode, it->enabled);

        restore_.clear();
    }

   private:
    struct Restore {
        std::uint16_t mode;
        bool enabled;
    };

    void set(std::uint16_t mode, bool enabled) {
        if (out_ == nullptr) return;

        detail::set_private_mode(*out_, mode, enabled);
        record(mode, !enabled);
    }

    void record(std::uint16_t mode, bool enabled) {
        for (auto& item : restore_) {
            if (item.mode == mode) {
                item.enabled = enabled;
                return;
            }
        }

        restore_.push_back(Restore{mode, enabled});
    }

    S* out_;
    std::vector<Restore> restore_;
};

}  // namespace ansi

#endif  // ANSI_MODE_HPP
