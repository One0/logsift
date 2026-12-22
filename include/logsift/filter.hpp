#pragma once

#include "logsift/log_entry.hpp"

#include <optional>
#include <string>

namespace logsift {

/// Ustawienia filtrowania przekazywane z wiersza poleceń (CLI).
struct FilterOptions {
    /// Minimalny poziom logu, który ma zostać przepuszczony.
    /// Jeśli std::nullopt, nie filtrujemy po poziomie (przechodzi wszystko).
    std::optional<LogLevel> min_level;

    /// Tekst, który musi wystąpić w oryginalnej linii logu.
    /// Jeśli pusty, nie filtrujemy po treści.
    std::string contains;

    /// Czy podczas wyszukiwania tekstu ignorować wielkość liter (np. "error" == "ERROR").
    bool ignore_case = false;
};

/// Sprawdza, czy dany wpis logu spełnia wszystkie aktywne warunki filtra.
/// Zwraca true, jeśli wpis powinien zostać wypisany na wyjście.
[[nodiscard]] bool matches_filter(const LogEntry& entry, const FilterOptions& options) noexcept;

} // namespace logsift