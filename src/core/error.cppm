export module chiz:core.error;

import std;

export namespace chiz {

enum class ErrorCode : std::uint8_t {
    IoError,
    TerminalNotTty,
    InvalidState,
    InvalidArgument,
    ParseError,
    SignalError,
    EpollError,
    Unsupported,
};

[[nodiscard]] constexpr std::string_view to_string(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::IoError: return "IoError";
        case ErrorCode::TerminalNotTty: return "TerminalNotTty";
        case ErrorCode::InvalidState: return "InvalidState";
        case ErrorCode::InvalidArgument: return "InvalidArgument";
        case ErrorCode::ParseError: return "ParseError";
        case ErrorCode::SignalError: return "SignalError";
        case ErrorCode::EpollError: return "EpollError";
        case ErrorCode::Unsupported: return "Unsupported";
    }
    std::unreachable();
}

struct Error {
    ErrorCode code = ErrorCode::InvalidState;
    std::string message{};
    int sys_errno = 0;

    [[nodiscard]] bool operator==(const Error&) const = default;
};

template <typename T>
using Result = std::expected<T, Error>;

[[nodiscard]] inline std::unexpected<Error> make_error(
    ErrorCode code,
    std::string message,
    int sys_errno = 0
) {
    return std::unexpected<Error>{Error{code, std::move(message), sys_errno}};
}

} // namespace chiz

template <>
struct std::formatter<chiz::Error> {
    constexpr auto parse(std::format_parse_context& ctx) {
        return ctx.begin();
    }

    auto format(const chiz::Error& err, std::format_context& ctx) const {
        if (err.sys_errno != 0) {
            return std::format_to(
                ctx.out(),
                "[{}] {} (errno={})",
                chiz::to_string(err.code),
                err.message,
                err.sys_errno
            );
        }
        return std::format_to(
            ctx.out(),
            "[{}] {}",
            chiz::to_string(err.code),
            err.message
        );
    }
};
