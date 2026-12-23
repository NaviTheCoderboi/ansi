#ifndef ANSI_PARSER_HPP
#define ANSI_PARSER_HPP

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <utility>

#include "ansi/event.hpp"

namespace ansi {

enum class State : std::uint8_t {
    Ground,
    Escape,
    EscapeIntermediate,
    CsiEntry,
    CsiParam,
    CsiIntermediate,
    CsiIgnore,
    DcsEntry,
    DcsParam,
    DcsIntermediate,
    DcsPassthrough,
    DcsIgnore,
    OscString,
    SosPmApcString,
    Ss3,
};

inline constexpr std::size_t kDefaultMaxOsc = 4096;
inline constexpr std::size_t kDefaultMaxDcs = 4096;

template <class Handler, std::size_t MaxOsc = kDefaultMaxOsc,
          std::size_t MaxDcs = kDefaultMaxDcs, bool EmitDel = false>
    requires std::invocable<Handler&, const Event&>
class Parser {
   public:
    explicit Parser(Handler handler)
        : handler_(std::forward<Handler>(handler)) {}

    void feed(std::span<const std::byte> bytes) {
        feed(std::string_view{reinterpret_cast<const char*>(bytes.data()),
                              bytes.size()});
    }

    void feed(std::string_view data) {
        const char* p = data.data();
        const char* const end = p + data.size();

        while (p != end) {
            const auto b = static_cast<std::uint8_t>(*p);

            if (state_ == State::Ground) {
                if (u8_len_ != 0 || (b >= 0x20 && b != 0x7F)) {
                    p = ground_text(p, end);

                    continue;
                }
            } else if (b >= 0x80 && !is_string_state(state_)) {
                state_ = State::Ground;
                after_string_ = false;

                continue;
            }

            ++p;

            if (b == 0x18 || b == 0x1A) {
                osc_len_ = 0;
                dcs_len_ = 0;
                state_ = State::Ground;
                after_string_ = false;

                emit(Execute{b});

                continue;
            }
            if (b == 0x1B) {
                enter_escape();
                continue;
            }

            step(b);
        }
    }

    [[nodiscard]] State state() const noexcept { return state_; }

    [[nodiscard]] bool pending() const noexcept {
        return state_ != State::Ground || u8_len_ != 0;
    }

    // True while the parser is buffering a partial sequence or UTF-8
    // codepoint. Callers that need an escape timeout can use this instead of
    // tracking raw bytes themselves.
    [[nodiscard]] bool mid_sequence() const noexcept { return pending(); }

    // True when the only buffered input is an ESC that may still become an
    // Alt+key, a CSI, an SS3 sequence or a string introducer.
    [[nodiscard]] bool mid_escape() const noexcept {
        return state_ == State::Escape;
    }

    void reset() noexcept {
        state_ = State::Ground;
        clear_sequence();
        osc_len_ = 0;
        dcs_len_ = 0;
        u8_len_ = 0;
        after_string_ = false;
    }

    Handler& handler() noexcept { return handler_; }

   private:
    template <class E>
    void emit(E&& e) {
        const Event ev{std::forward<E>(e)};
        handler_(ev);
    }

    static constexpr bool is_string_state(State s) noexcept {
        return s == State::OscString || s == State::SosPmApcString ||
               s == State::DcsPassthrough || s == State::DcsIgnore;
    }

    void clear_sequence() noexcept {
        params_ = {};
        inter_ = {};
        marker_ = 0;
        dcs_final_ = 0;
        overflow_ = false;
    }

    void emit_replacement() {
        emit(Print{std::string_view{"\xEF\xBF\xBD", 3}});
    }

    struct Utf8 {
        enum class Kind : std::uint8_t { Ok, Short, Bad };

        Kind kind;
        std::uint8_t len;
    };

    static Utf8 classify(const char* s, std::size_t avail) noexcept {
        const auto b0 = static_cast<std::uint8_t>(s[0]);
        std::uint8_t need = 0;
        std::uint8_t lo = 0x80;
        std::uint8_t hi = 0xBF;

        if (b0 >= 0xC2 && b0 <= 0xDF) {
            need = 2;
        } else if (b0 >= 0xE0 && b0 <= 0xEF) {
            need = 3;

            if (b0 == 0xE0)
                lo = 0xA0;
            else if (b0 == 0xED)
                hi = 0x9F;
        } else if (b0 >= 0xF0 && b0 <= 0xF4) {
            need = 4;

            if (b0 == 0xF0)
                lo = 0x90;
            else if (b0 == 0xF4)
                hi = 0x8F;
        } else {
            return {Utf8::Kind::Bad, 0};
        }

        const std::size_t n = std::min<std::size_t>(avail, need);

        for (std::size_t i = 1; i < n; ++i) {
            const auto b = static_cast<std::uint8_t>(s[i]);
            const bool ok =
                i == 1 ? (b >= lo && b <= hi) : (b >= 0x80 && b <= 0xBF);

            if (!ok) return {Utf8::Kind::Bad, static_cast<std::uint8_t>(i)};
        }

        if (avail < need)
            return {Utf8::Kind::Short, static_cast<std::uint8_t>(avail)};

        return {Utf8::Kind::Ok, need};
    }

    const char* ground_text(const char* p, const char* end) {
        if (u8_len_ != 0) {
            char tmp[4];
            std::memcpy(tmp, u8_.data(), u8_len_);

            const std::size_t k = std::min<std::size_t>(
                static_cast<std::size_t>(end - p), 4u - u8_len_);
            std::memcpy(tmp + u8_len_, p, k);

            const Utf8 r = classify(tmp, u8_len_ + k);
            switch (r.kind) {
                case Utf8::Kind::Ok:
                    p += r.len - u8_len_;
                    u8_len_ = 0;
                    emit(Print{std::string_view{tmp, r.len}});

                    break;
                case Utf8::Kind::Short:
                    std::memcpy(u8_.data(), tmp, r.len);
                    u8_len_ = r.len;
                    p += k;

                    break;
                case Utf8::Kind::Bad:
                    p += r.len - u8_len_;
                    u8_len_ = 0;
                    emit_replacement();

                    break;
            }
            return p;
        }

        const char* start = p;
        auto flush = [&](const char* upto) {
            if (upto != start) emit(Print{std::string_view{start, upto}});
        };

        while (p != end) {
            const auto b = static_cast<std::uint8_t>(*p);
            if (b >= 0x20 && b < 0x7F) {
                ++p;
                continue;
            }

            if (b < 0x20 || b == 0x7F) break;

            const Utf8 r = classify(p, static_cast<std::size_t>(end - p));
            if (r.kind == Utf8::Kind::Ok) {
                p += r.len;
            } else if (r.kind == Utf8::Kind::Short) {
                flush(p);
                std::memcpy(u8_.data(), p, r.len);
                u8_len_ = r.len;

                return end;
            } else {
                flush(p);
                emit_replacement();
                p += std::max<std::uint8_t>(r.len, 1);
                start = p;
            }
        }

        flush(p);

        return p;
    }

    void enter_escape() {
        switch (state_) {
            case State::OscString:
                end_osc();
                after_string_ = true;

                break;
            case State::DcsPassthrough:
                end_dcs();
                after_string_ = true;

                break;
            case State::DcsIgnore:
            case State::SosPmApcString:
                after_string_ = true;

                break;
            default:

                after_string_ = false;
                break;
        }

        clear_sequence();
        state_ = State::Escape;
    }

    void end_osc() {
        if (!overflow_) emit(Osc{std::string_view{osc_buf_.data(), osc_len_}});

        osc_len_ = 0;
    }

    void end_dcs() {
        if (!overflow_)
            emit(Dcs{params_, inter_, marker_, dcs_final_,
                     std::string_view{dcs_buf_.data(), dcs_len_}});

        dcs_len_ = 0;
    }

    void collect(char c) noexcept {
        if (inter_.count < kMaxIntermediates)
            inter_.bytes[inter_.count++] = c;
        else
            overflow_ = true;
    }

    bool param(std::uint8_t b) noexcept {
        if (params_.count == 0) {
            params_.count = 1;
            params_.values[0] = 0;
        }
        if (b >= '0' && b <= '9') {
            auto& v = params_.values[params_.count - 1];
            const std::uint64_t n = std::uint64_t{v} * 10 + (b - '0');
            constexpr std::uint64_t max =
                std::numeric_limits<std::uint32_t>::max();

            v = static_cast<std::uint32_t>(n > max ? max : n);

            return true;
        }

        if (params_.count == kMaxParams) return false;

        if (b == ':')
            params_.colon_mask |=
                static_cast<std::uint16_t>(1u << params_.count);
        params_.values[params_.count++] = 0;

        return true;
    }

    void esc_dispatch(std::uint8_t b) {
        state_ = State::Ground;

        if (!overflow_) emit(Esc{inter_, static_cast<char>(b)});
    }

    void csi_dispatch(std::uint8_t b) {
        state_ = State::Ground;

        emit(Csi{params_, inter_, marker_, static_cast<char>(b)});
    }

    void step(std::uint8_t b) {
        switch (state_) {
            case State::Ground:
                if (b != 0x7F || EmitDel) emit(Execute{b});
                return;
            case State::Escape:
                return escape(b);
            case State::EscapeIntermediate:
                return escape_intermediate(b);
            case State::CsiEntry:
                return csi_entry(b);
            case State::CsiParam:
                return csi_param(b);
            case State::CsiIntermediate:
                return csi_intermediate(b);
            case State::CsiIgnore:
                return csi_ignore(b);
            case State::DcsEntry:
                return dcs_entry(b);
            case State::DcsParam:
                return dcs_param(b);
            case State::DcsIntermediate:
                return dcs_intermediate(b);
            case State::DcsPassthrough:
                return dcs(b);
            case State::DcsIgnore:
            case State::SosPmApcString:
                return;
            case State::OscString:
                return osc(b);
            case State::Ss3:
                return ss3(b);
        }
    }

    void escape(std::uint8_t b) {
        if (after_string_) {
            after_string_ = false;

            if (b == '\\') {
                state_ = State::Ground;

                return;
            }
        }

        if (b < 0x20) return emit(Execute{b});

        if (b <= 0x2F) {
            collect(static_cast<char>(b));
            state_ = State::EscapeIntermediate;

            return;
        }

        switch (b) {
            case 0x7F:
                return;
            case 'P':
                state_ = State::DcsEntry;
                return;
            case '[':
                state_ = State::CsiEntry;
                return;
            case ']':
                osc_len_ = 0;
                state_ = State::OscString;
                return;
            case 'O':
                state_ = State::Ss3;
                return;
            case 'X':
            case '^':
            case '_':
                state_ = State::SosPmApcString;
                return;
            default:
                return esc_dispatch(b);
        }
    }

    void escape_intermediate(std::uint8_t b) {
        if (b < 0x20) return emit(Execute{b});

        if (b <= 0x2F) return collect(static_cast<char>(b));

        if (b == 0x7F) return;

        esc_dispatch(b);
    }

    void csi_entry(std::uint8_t b) {
        if (b < 0x20) return emit(Execute{b});

        if (b <= 0x2F) {
            collect(static_cast<char>(b));
            state_ = State::CsiIntermediate;
        } else if (b <= 0x3B) {
            state_ = param(b) ? State::CsiParam : State::CsiIgnore;
        } else if (b <= 0x3F) {
            marker_ = static_cast<char>(b);
            state_ = State::CsiParam;
        } else if (b == 0x7F) {
            // ...
        } else {
            csi_dispatch(b);
        }
    }

    void csi_param(std::uint8_t b) {
        if (b < 0x20) return emit(Execute{b});

        if (b <= 0x2F) {
            collect(static_cast<char>(b));
            state_ = overflow_ ? State::CsiIgnore : State::CsiIntermediate;
        } else if (b <= 0x3B) {
            if (!param(b)) state_ = State::CsiIgnore;
        } else if (b <= 0x3F) {
            state_ = State::CsiIgnore;
        } else if (b == 0x7F) {
            // ...
        } else {
            csi_dispatch(b);
        }
    }

    void csi_intermediate(std::uint8_t b) {
        if (b < 0x20) return emit(Execute{b});

        if (b <= 0x2F) {
            collect(static_cast<char>(b));
            if (overflow_) state_ = State::CsiIgnore;
        } else if (b <= 0x3F) {
            state_ = State::CsiIgnore;
        } else if (b == 0x7F) {
            // ...
        } else {
            csi_dispatch(b);
        }
    }

    void csi_ignore(std::uint8_t b) {
        if (b < 0x20) return emit(Execute{b});

        if (b >= 0x40 && b <= 0x7E) state_ = State::Ground;
    }

    void dcs_dispatch(std::uint8_t b) {
        dcs_final_ = static_cast<char>(b);
        dcs_len_ = 0;
        state_ = State::DcsPassthrough;
    }

    void dcs_entry(std::uint8_t b) {
        if (b < 0x20 || b == 0x7F) return;

        if (b <= 0x2F) {
            collect(static_cast<char>(b));
            state_ = State::DcsIntermediate;
        } else if (b <= 0x3B) {
            state_ = param(b) ? State::DcsParam : State::DcsIgnore;
        } else if (b <= 0x3F) {
            marker_ = static_cast<char>(b);
            state_ = State::DcsParam;
        } else {
            dcs_dispatch(b);
        }
    }

    void dcs_param(std::uint8_t b) {
        if (b < 0x20 || b == 0x7F) return;

        if (b <= 0x2F) {
            collect(static_cast<char>(b));
            state_ = overflow_ ? State::DcsIgnore : State::DcsIntermediate;
        } else if (b <= 0x3B) {
            if (!param(b)) state_ = State::DcsIgnore;
        } else if (b <= 0x3F) {
            state_ = State::DcsIgnore;
        } else {
            dcs_dispatch(b);
        }
    }

    void dcs_intermediate(std::uint8_t b) {
        if (b < 0x20 || b == 0x7F) return;

        if (b <= 0x2F) {
            collect(static_cast<char>(b));
            if (overflow_) state_ = State::DcsIgnore;
        } else if (b <= 0x3F) {
            state_ = State::DcsIgnore;
        } else {
            dcs_dispatch(b);
        }
    }

    void dcs(std::uint8_t b) {
        if (b < 0x20 || b == 0x7F) return;

        if (dcs_len_ == MaxDcs) {
            overflow_ = true;

            return;
        }

        dcs_buf_[dcs_len_++] = static_cast<char>(b);
    }

    void ss3(std::uint8_t b) {
        if (b < 0x20) return emit(Execute{b});

        if (b >= 0x40 && b <= 0x7E) {
            state_ = State::Ground;
            emit(Ss3{static_cast<char>(b)});
        } else if (b == 0x7F) {
            // Ignore DEL
        } else {
            state_ = State::Ground;
        }
    }

    void osc(std::uint8_t b) {
        if (b == 0x07) {
            end_osc();
            state_ = State::Ground;
            return;
        }

        if (b < 0x20) return;

        if (osc_len_ == MaxOsc) {
            overflow_ = true;

            return;
        }

        osc_buf_[osc_len_++] = static_cast<char>(b);
    }

    Handler handler_;
    State state_ = State::Ground;

    CsiParams params_{};
    Intermediates inter_{};
    char marker_ = 0;
    bool overflow_ = false;
    bool after_string_ = false;

    std::array<char, MaxOsc> osc_buf_{};
    std::size_t osc_len_ = 0;

    std::array<char, MaxDcs> dcs_buf_{};
    std::size_t dcs_len_ = 0;
    char dcs_final_ = 0;

    std::array<char, 4> u8_{};
    std::uint8_t u8_len_ = 0;
};

template <class Handler>
using InputParser = Parser<Handler, kDefaultMaxOsc, kDefaultMaxDcs, true>;

};  // namespace ansi

#endif  // ANSI_PARSER_HPP