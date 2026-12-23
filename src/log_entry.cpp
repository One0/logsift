#include "logsift/log_entry.hpp"

#include <cctype>

namespace logsift {

namespace {

/// Usuwa białe znaki (spacje, tabulatory) z początku widoku tekstu.
[[nodiscard]] std::string_view trim_left(std::string_view sv) noexcept {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front())) != 0) {
        sv.remove_prefix(1);
    }
    return sv;
}

/// Porównuje dwa napisy bez rozróżniania wielkości liter.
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

/// Pobiera kolejny token oddzielony spacją lub tabulatorem i przesuwa 'rest' dalej.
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

/// Zdejmuje otaczające nawiasy kwadratowe, np. "[ERROR]" -> "ERROR".
[[nodiscard]] std::string_view strip_brackets(std::string_view token) noexcept {
    if (token.size() >= 2 && token.front() == '[' && token.back() == ']') {
        return token.substr(1, token.size() - 2);
    }
    return token;
}

/// Zwraca true, jeśli podany ciąg zawiera co najmniej jeden znak zamykający cudzysłów
/// z uwzględnieniem znaków ucieczki (\").
[[nodiscard]] std::optional<std::string_view> read_json_string(std::string_view text,
                                                               std::size_t& pos) noexcept {
    if (pos >= text.size() || text[pos] != '"') {
        return std::nullopt;
    }
    ++pos; // Pomijamy cudzysłów otwierający.
    const std::size_t start = pos;

    while (pos < text.size()) {
        const char ch = text[pos];
        if (ch == '\\') {
            // Pomijamy znak ucieczki oraz znak po nim (np. \" lub \\).
            pos += (pos + 1 < text.size()) ? 2 : 1;
            continue;
        }
        if (ch == '"') {
            const std::string_view value = text.substr(start, pos - start);
            ++pos; // Pomijamy cudzysłów zamykający.
            return value;
        }
        ++pos;
    }

    // Nie znaleziono cudzysłowu zamykającego — uszkodzony JSON.
    return std::nullopt;
}

/// Pomija białe znaki w tekście JSON, przesuwając indeks 'pos'.
void skip_json_ws(std::string_view text, std::size_t& pos) noexcept {
    while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos])) != 0) {
        ++pos;
    }
}

/// Pomija pojedynczą wartość JSON (np. liczbę, true/false/null, tablicę lub obiekt),
/// gdy klucz nie jest dla nas istotny.
void skip_json_value(std::string_view text, std::size_t& pos) noexcept {
    skip_json_ws(text, pos);
    if (pos >= text.size()) {
        return;
    }

    if (text[pos] == '"') {
        (void)read_json_string(text, pos);
        return;
    }

    // Dla zagnieżdżonych obiektów {} lub tablic [] śledzimy głębokość nawiasów.
    if (text[pos] == '{' || text[pos] == '[') {
        const char open = text[pos];
        const char close = (open == '{') ? '}' : ']';
        int depth = 0;
        while (pos < text.size()) {
            if (text[pos] == '"') {
                (void)read_json_string(text, pos);
                continue;
            }
            if (text[pos] == open) {
                ++depth;
            } else if (text[pos] == close) {
                --depth;
                if (depth == 0) {
                    ++pos;
                    return;
                }
            }
            ++pos;
        }
        return;
    }

    // Dla liczb, booli i null idziemy do najbliższego separatora.
    while (pos < text.size() && text[pos] != ',' && text[pos] != '}') {
        ++pos;
    }
}

/// Lekki, zero-copy parser płaskich linii JSON Lines.
/// Zwraca std::nullopt, jeśli linia nie jest poprawnym obiektem JSON
/// lub nie zawiera żadnego rozpoznanego pola logu.
[[nodiscard]] std::optional<LogEntry> try_parse_json_line(std::string_view line) noexcept {
    std::string_view trimmed = trim_left(line);
    if (trimmed.empty() || trimmed.front() != '{') {
        return std::nullopt;
    }

    LogEntry entry;
    entry.raw = line;
    bool matched_any_field = false;

    std::size_t pos = 1; // Zaczynamy tuż po '{'.
    while (pos < trimmed.size()) {
        skip_json_ws(trimmed, pos);
        if (pos >= trimmed.size() || trimmed[pos] == '}') {
            break;
        }

        const auto key = read_json_string(trimmed, pos);
        if (!key.has_value()) {
            return std::nullopt;
        }

        skip_json_ws(trimmed, pos);
        if (pos >= trimmed.size() || trimmed[pos] != ':') {
            return std::nullopt;
        }
        ++pos; // Pomijamy ':'.
        skip_json_ws(trimmed, pos);

        // Sprawdzamy, czy wartość jest ciągiem znaków; jeśli nie — pomijamy ją.
        if (pos < trimmed.size() && trimmed[pos] == '"') {
            const auto value = read_json_string(trimmed, pos);
            if (!value.has_value()) {
                return std::nullopt;
            }

            if (equals_ignore_case(*key, "timestamp") || equals_ignore_case(*key, "time") ||
                equals_ignore_case(*key, "ts")) {
                entry.timestamp = *value;
                matched_any_field = true;
            } else if (equals_ignore_case(*key, "level") || equals_ignore_case(*key, "lvl") ||
                       equals_ignore_case(*key, "severity")) {
                if (const auto parsed = parse_level(*value)) {
                    entry.level = *parsed;
                    matched_any_field = true;
                }
            } else if (equals_ignore_case(*key, "message") || equals_ignore_case(*key, "msg") ||
                       equals_ignore_case(*key, "error")) {
                if (entry.message.empty()) {
                    entry.message = *value;
                    matched_any_field = true;
                }
            }
        } else {
            skip_json_value(trimmed, pos);
        }

        skip_json_ws(trimmed, pos);
        if (pos < trimmed.size() && trimmed[pos] == ',') {
            ++pos; // Przechodzimy do kolejnej pary klucz:wartość.
        }
    }

    if (!matched_any_field) {
        return std::nullopt;
    }
    return entry;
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
    // 1. Najpierw próbujemy sparsować linię jako JSON Lines (jeśli zaczyna się od '{').
    if (const auto json_entry = try_parse_json_line(line)) {
        return *json_entry;
    }

    // 2. Fallback: klasyczny parser tekstowy.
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
