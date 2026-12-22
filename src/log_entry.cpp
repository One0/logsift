#include "logsift/log_entry.hpp"

#include <cctype>

namespace logsift {

namespace {

[[nodiscard]] std::string_view trim_left(std::string_view sv) noexcept {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front())) != 0) {
        sv.remove_prefix(1);
    }
    return sv;
}

[[nodiscard]] bool equals_ignore_case(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::string_view next_token(std::string_view& rest) noexcept {
    rest = trim_left(rest);
    const std::size_t space_pos = rest.find_first_of(" \t");
    if (space_pos == std::string_view::npos) {
        std::string_view token = rest;
        rest = {};
        return token;
    }
    std::string_view token = rest.substr(0, space_pos);
    rest.remove_prefix(space_pos);
    return token;
}

[[nodiscard]] std::string_view strip_brackets(std::string_view token) noexcept {
    if (token.size() >= 2 && token.front() == '[' && token.back() == ']') {
        return token.substr(1, token.size() - 2);
    }
    return token;
}

} // namespace

std::string_view to_string(LogLevel level) noexcept {
    switch (level) {
    case LogLevel::Trace:
        return "TRACE";
    case LogLevel::Debug:
        return "DEBUG";
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warn:
        return "WARN";
    case LogLevel::Error:
        return "ERROR";
    case LogLevel::Fatal:
        return "FATAL";
    case LogLevel::Unknown:
        return "UNKNOWN";
    }
    return "UNKNOWN";
}

std::optional<LogLevel> parse_level(std::string_view token) noexcept {
    const std::string_view clean = strip_brackets(token);
    if (equals_ignore_case(clean, "TRACE")) {
        return LogLevel::Trace;
    }
    if (equals_ignore_case(clean, "DEBUG")) {
        return LogLevel::Debug;
    }
    if (equals_ignore_case(clean, "INFO")) {
        return LogLevel::Info;
    }
    if (equals_ignore_case(clean, "WARN") || equals_ignore_case(clean, "WARNING")) {
        return LogLevel::Warn;
    }
    if (equals_ignore_case(clean, "ERROR") || equals_ignore_case(clean, "ERR")) {
        return LogLevel::Error;
    }
    if (equals_ignore_case(clean, "FATAL") || equals_ignore_case(clean, "CRITICAL")) {
        return LogLevel::Fatal;
    }
    return std::nullopt;
}

LogEntry parse_log_line(std::string_view line) noexcept {
    LogEntry entry;
    entry.raw = line;

    std::string_view rest = trim_left(line);
    if (rest.empty()) {
        return entry;
    }

    const std::string_view first = next_token(rest);
    if (const auto maybe_level = parse_level(first)) {
        entry.level = *maybe_level;
        entry.message = trim_left(rest);
        return entry;
    }

    std::string_view after_second = rest;
    const std::string_view second = next_token(after_second);
    if (const auto maybe_level = parse_level(second)) {
        entry.timestamp = first;
        entry.level = *maybe_level;
        entry.message = trim_left(after_second);
        return entry;
    }

    entry.message = trim_left(line);
    return entry;
}

} // namespace logsift