#pragma once

#include "logsift/log_entry.hpp"

#include <array>
#include <cstddef>
#include <ostream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace logsift {

/// Zbiera statystyki z przetworzonych wpisów logów:
/// - łączną liczbę linii,
/// - liczbę wpisów na każdym poziomie logu,
/// - częstotliwość komunikatów błędów (ERROR i FATAL).
class LogStats {
public:
    /// Dodaje pojedynczy wpis logu do statystyk.
    /// Parametr 'normalized_message' to treść komunikatu (np. po opcjonalnym maskowaniu).
    void record(LogLevel level, std::string_view normalized_message);

    /// Scala statystyki z innego obiektu LogStats (używane po zakończeniu pracy wątków).
    void merge(const LogStats& other);

    /// Łączna liczba wszystkich zarejestrowanych wpisów.
    [[nodiscard]] std::size_t total_lines() const noexcept { return total_lines_; }

    /// Liczba wpisów dla wskazanego poziomu logu.
    [[nodiscard]] std::size_t count_for(LogLevel level) const noexcept;

    /// Zwraca maksymalnie 'limit' najczęstszych komunikatów błędów (ERROR/FATAL),
    /// posortowanych malejąco po liczbie wystąpień (a przy remisie alfabetycznie).
    [[nodiscard]] std::vector<std::pair<std::string, std::size_t>>
    top_errors(std::size_t limit = 5) const;

    /// Wypisuje czytelne podsumowanie statystyk do podanego strumienia wyjściowego.
    void print(std::ostream& out, std::size_t top_limit = 5) const;

private:
    /// Liczba wszystkich wartości w enum LogLevel (Trace..Unknown = 7).
    static constexpr std::size_t kLevelCount = 7;

    std::size_t total_lines_ = 0;
    std::array<std::size_t, kLevelCount> level_counts_{};
    std::unordered_map<std::string, std::size_t> error_counts_;
};

} // namespace logsift
