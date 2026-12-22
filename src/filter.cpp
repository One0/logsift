#include "logsift/filter.hpp"

#include <algorithm>
#include <cctype>

namespace logsift {

namespace {

/// Przypisuje poziomowi logu wartość liczbową, aby łatwo porównywać ich ważność.
/// Np. Error (4) >= Warn (3). Unknown ma najniższą wartość (-1).
[[nodiscard]] int level_rank(LogLevel level) noexcept {
    switch (level) {
    case LogLevel::Unknown:
        return -1;
    case LogLevel::Trace:
        return 0;
    case LogLevel::Debug:
        return 1;
    case LogLevel::Info:
        return 2;
    case LogLevel::Warn:
        return 3;
    case LogLevel::Error:
        return 4;
    case LogLevel::Fatal:
        return 5;
    }
    return -1;
}

/// Sprawdza, czy ciąg 'needle' występuje w 'haystack' bez rozróżniania wielkości liter.
[[nodiscard]] bool contains_ignore_case(std::string_view haystack,
                                        std::string_view needle) noexcept {
    if (needle.empty()) {
        return true;
    }
    if (needle.size() > haystack.size()) {
        return false;
    }

    // std::search szuka pierwszego dopasowania podciągu według własnego komparatora znaków.
    const auto it = std::search(
        haystack.begin(), haystack.end(), needle.begin(), needle.end(),
        [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); });

    return it != haystack.end();
}

} // namespace

bool matches_filter(const LogEntry& entry, const FilterOptions& options) noexcept {
    // 1. Sprawdzenie minimalnego poziomu logu (jeśli użytkownik go podał).
    if (options.min_level.has_value()) {
        if (level_rank(entry.level) < level_rank(*options.min_level)) {
            return false;
        }
    }

    // 2. Sprawdzenie, czy linia zawiera szukaną frazę (jeśli ją podano).
    if (!options.contains.empty()) {
        const bool found = options.ignore_case
                               ? contains_ignore_case(entry.raw, options.contains)
                               : (entry.raw.find(options.contains) != std::string_view::npos);
        if (!found) {
            return false;
        }
    }

    return true;
}

} // namespace logsift