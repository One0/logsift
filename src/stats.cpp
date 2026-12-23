#include "logsift/stats.hpp"

#include <algorithm>
#include <array>

namespace logsift {

namespace {

/// Zamienia enum LogLevel na indeks tablicy (0..6).
[[nodiscard]] std::size_t level_index(LogLevel level) noexcept {
    switch (level) {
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
    case LogLevel::Unknown:
        return 6;
    }
    return 6;
}

/// Kolejność poziomów podczas wypisywania podsumowania.
constexpr std::array<LogLevel, 7> kOrderedLevels = {
    LogLevel::Fatal, LogLevel::Error, LogLevel::Warn,    LogLevel::Info,
    LogLevel::Debug, LogLevel::Trace, LogLevel::Unknown,
};

} // namespace

void LogStats::record(LogLevel level, std::string_view normalized_message) {
    ++total_lines_;
    ++level_counts_[level_index(level)];

    // Zliczamy powtórzenia komunikatów tylko dla najpoważniejszych poziomów.
    if (level == LogLevel::Error || level == LogLevel::Fatal) {
        std::string key(normalized_message);
        if (key.empty()) {
            key = "<empty message>";
        }
        ++error_counts_[std::move(key)];
    }
}

void LogStats::merge(const LogStats& other) {
    total_lines_ += other.total_lines_;
    for (std::size_t i = 0; i < kLevelCount; ++i) {
        level_counts_[i] += other.level_counts_[i];
    }
    for (const auto& [msg, count] : other.error_counts_) {
        error_counts_[msg] += count;
    }
}

std::size_t LogStats::count_for(LogLevel level) const noexcept {
    return level_counts_[level_index(level)];
}

std::vector<std::pair<std::string, std::size_t>> LogStats::top_errors(std::size_t limit) const {
    if (limit == 0 || error_counts_.empty()) {
        return {};
    }

    // Kopiujemy wpisy z mapy do wektora, aby móc je posortować.
    std::vector<std::pair<std::string, std::size_t>> entries;
    entries.reserve(error_counts_.size());
    for (const auto& [msg, count] : error_counts_) {
        entries.emplace_back(msg, count);
    }

    const std::size_t result_size = std::min(limit, entries.size());

    // partial_sort sortuje tylko pierwszych 'result_size' elementów — szybciej niż pełny sort,
    // gdy unikalnych komunikatów błędów są tysiące, a potrzebujemy np. tylko top 5.
    std::partial_sort(entries.begin(),
                      entries.begin() + static_cast<std::ptrdiff_t>(result_size), entries.end(),
                      [](const auto& a, const auto& b) {
                          if (a.second != b.second) {
                              return a.second > b.second; // Malejąco po liczbie wystąpień.
                          }
                          return a.first < b.first; // Przy remisie alfabetycznie.
                      });

    entries.resize(result_size);
    return entries;
}

void LogStats::print(std::ostream& out, std::size_t top_limit) const {
    out << "Summary\n";
    out << "-------\n";
    out << "Total lines: " << total_lines_ << "\n\n";

    out << "By level:\n";
    for (const LogLevel level : kOrderedLevels) {
        const std::size_t count = count_for(level);
        if (count > 0) {
            out << "  " << to_string(level) << ": " << count << "\n";
        }
    }

    const auto top = top_errors(top_limit);
    if (!top.empty()) {
        out << "\nTop errors:\n";
        for (const auto& [msg, count] : top) {
            out << "  [" << count << "x] " << msg << "\n";
        }
    }
}

} // namespace logsift
