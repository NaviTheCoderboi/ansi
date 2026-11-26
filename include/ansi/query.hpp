#ifndef ANSI_QUERY_HPP
#define ANSI_QUERY_HPP

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

#include "ansi/csi.hpp"
#include "ansi/event.hpp"
#include "ansi/sink.hpp"

namespace ansi {

struct Da1Reply {
    std::vector<std::uint32_t> attributes;

    [[nodiscard]] bool has(std::uint32_t attribute) const noexcept {
        return std::find(attributes.begin(), attributes.end(), attribute) !=
               attributes.end();
    }

    friend bool operator==(const Da1Reply&, const Da1Reply&) = default;
};

struct Da2Reply {
    std::uint32_t terminal_type = 0;
    std::uint32_t firmware_version = 0;
    std::uint32_t rom_cartridge = 0;

    friend bool operator==(const Da2Reply&, const Da2Reply&) = default;
};

struct XtVersionReply {
    std::string text;

    friend bool operator==(const XtVersionReply&,
                           const XtVersionReply&) = default;
};

enum class DecrqmState : std::uint8_t {
    Unknown,
    NotRecognized,
    Set,
    Reset,
    PermanentlySet,
    PermanentlyReset,
};

struct DecrqmReply {
    std::uint32_t mode = 0;
    bool private_mode = false;
    DecrqmState state = DecrqmState::Unknown;

    friend bool operator==(const DecrqmReply&, const DecrqmReply&) = default;
};

struct KittyKeyboardReply {
    std::uint16_t flags = 0;

    friend bool operator==(const KittyKeyboardReply&,
                           const KittyKeyboardReply&) = default;
};

using QueryReply = std::variant<Da1Reply, Da2Reply, XtVersionReply, DecrqmReply,
                                KittyKeyboardReply>;

template <Sink S>
void query_da1(S& out) {
    out.write("\x1b[c");
}

template <Sink S>
void query_da2(S& out) {
    out.write("\x1b[>c");
}

template <Sink S>
void query_xtversion(S& out) {
    out.write("\x1b[>0q");
}

template <Sink S>
void query_decrqm(S& out, std::uint32_t mode, bool private_mode = true) {
    out.write("\x1b[");

    if (private_mode) out.write("?");

    fmt::write_uint(out, mode);
    out.write("$p");
}

template <Sink S>
void query_kitty_keyboard(S& out) {
    out.write("\x1b[?u");
}

template <Sink S>
void query_barrier(S& out) {
    query_da1(out);
}

template <Sink S>
void query_features(S& out) {
    query_xtversion(out);
    query_kitty_keyboard(out);
    query_da2(out);
    query_barrier(out);
}

inline std::optional<QueryReply> decode_query_reply(const Event& event) {
    if (const auto* dcs = std::get_if<Dcs>(&event)) {
        if (dcs->private_marker == '>' && dcs->final == '|' &&
            dcs->intermediates.view().empty()) {
            return XtVersionReply{std::string{dcs->payload}};
        }

        return std::nullopt;
    }

    const auto* csi = std::get_if<Csi>(&event);
    if (csi == nullptr) return std::nullopt;

    const auto intermediates = csi->intermediates.view();

    if (csi->final == 'c' && intermediates.empty()) {
        if (csi->private_marker == '?') {
            Da1Reply reply;
            reply.attributes.reserve(csi->params.size());

            for (std::size_t i = 0; i < csi->params.size(); ++i)
                reply.attributes.push_back(csi->params[i]);

            return reply;
        }

        if (csi->private_marker == '>') {
            return Da2Reply{
                .terminal_type = csi->params[0],
                .firmware_version = csi->params[1],
                .rom_cartridge = csi->params[2],
            };
        }
    }

    if (csi->final == 'u' && csi->private_marker == '?' &&
        intermediates.empty()) {
        return KittyKeyboardReply{
            .flags = static_cast<std::uint16_t>(
                std::min<std::uint32_t>(csi->params[0], 0xFFFF))};
    }

    if (csi->final == 'y' && intermediates == "$") {
        DecrqmReply reply;
        reply.mode = csi->params[0];
        reply.private_mode = csi->private_marker == '?';

        switch (csi->params[1]) {
            case 1:
                reply.state = DecrqmState::Set;
                break;
            case 2:
                reply.state = DecrqmState::Reset;
                break;
            case 3:
                reply.state = DecrqmState::PermanentlySet;
                break;
            case 4:
                reply.state = DecrqmState::PermanentlyReset;
                break;
            case 0:
                reply.state = DecrqmState::NotRecognized;
                break;
            default:
                reply.state = DecrqmState::Unknown;
                break;
        }

        return reply;
    }

    return std::nullopt;
}

class QueryCollector {
   public:
    void operator()(const Event& event) {
        const auto reply = decode_query_reply(event);
        if (!reply) return;

        std::visit(
            [this](const auto& value) {
                using T = std::decay_t<decltype(value)>;

                if constexpr (std::is_same_v<T, Da1Reply>)
                    da1_ = value;
                else if constexpr (std::is_same_v<T, Da2Reply>)
                    da2_ = value;
                else if constexpr (std::is_same_v<T, XtVersionReply>)
                    xtversion_ = value;
                else if constexpr (std::is_same_v<T, KittyKeyboardReply>)
                    kitty_keyboard_ = value;
                else if constexpr (std::is_same_v<T, DecrqmReply>)
                    decrqm_.push_back(value);
            },
            *reply);
    }

    [[nodiscard]] bool complete() const noexcept { return da1_.has_value(); }

    [[nodiscard]] const std::optional<Da1Reply>& da1() const noexcept {
        return da1_;
    }

    [[nodiscard]] const std::optional<Da2Reply>& da2() const noexcept {
        return da2_;
    }

    [[nodiscard]] const std::optional<XtVersionReply>& xtversion()
        const noexcept {
        return xtversion_;
    }

    [[nodiscard]] const std::optional<KittyKeyboardReply>& kitty_keyboard()
        const noexcept {
        return kitty_keyboard_;
    }

    [[nodiscard]] const std::vector<DecrqmReply>& decrqm() const noexcept {
        return decrqm_;
    }

    [[nodiscard]] bool supports_xtversion() const noexcept {
        return xtversion_.has_value();
    }

    [[nodiscard]] bool supports_kitty_keyboard() const noexcept {
        return kitty_keyboard_.has_value();
    }

    void reset() {
        da1_.reset();
        da2_.reset();
        xtversion_.reset();
        kitty_keyboard_.reset();
        decrqm_.clear();
    }

   private:
    std::optional<Da1Reply> da1_;
    std::optional<Da2Reply> da2_;
    std::optional<XtVersionReply> xtversion_;
    std::optional<KittyKeyboardReply> kitty_keyboard_;
    std::vector<DecrqmReply> decrqm_;
};

}  // namespace ansi

#endif  // ANSI_QUERY_HPP
