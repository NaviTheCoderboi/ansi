#ifndef ANSI_SINK_HPP
#define ANSI_SINK_HPP

#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>

namespace ansi {

template <class S>
concept Sink = requires(S& s, std::string_view sv) {
    { s.write(sv) } -> std::same_as<void>;
};

class StringSink {
   public:
    std::string buf;

    void write(std::string_view sv) { buf.append(sv); }
};

class FdSink {
    static constexpr std::size_t BUFFER_SIZE = 8192;

    int fd_;
    std::array<char, BUFFER_SIZE> buffer_{};
    std::size_t used_ = 0;
    int error_ = 0;

   public:
    explicit FdSink(int fd) noexcept : fd_(fd) {}

    ~FdSink() noexcept { (void)flush(); }

    FdSink(const FdSink&) = delete;
    FdSink& operator=(const FdSink&) = delete;

    void write(std::string_view sv) {
        if (error_) return;

        while (!sv.empty()) {
            if (used_ == BUFFER_SIZE) {
                if (!flush()) return;
            }

            const std::size_t available = BUFFER_SIZE - used_;
            const std::size_t count = std::min(available, sv.size());

            std::memcpy(buffer_.data() + used_, sv.data(), count);

            used_ += count;
            sv.remove_prefix(count);
        }
    }

    bool flush() noexcept {
        if (error_) return false;

        std::size_t sent = 0;

        while (sent < used_) {
            const ssize_t n = ::write(fd_, buffer_.data() + sent, used_ - sent);

            if (n > 0) {
                sent += static_cast<std::size_t>(n);
                continue;
            }

            if (n < 0 && errno == EINTR) continue;

            error_ = n == 0 ? EIO : errno;

            if (sent > 0) {
                std::memmove(buffer_.data(), buffer_.data() + sent,
                             used_ - sent);

                used_ -= sent;
            }

            return false;
        }

        used_ = 0;

        return true;
    }

    [[nodiscard]]
    int error() const noexcept {
        return error_;
    }
};

}  // namespace ansi

#endif  // ANSI_SINK_HPP