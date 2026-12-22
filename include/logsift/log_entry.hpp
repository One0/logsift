#pragma once

#include <optional>
#include <string_view>

namespace logsift {

/// Poziomy istotności wpisu w logu (od najbardziej szczegółowego do krytycznego).
enum class LogLevel {
    Trace,   ///< Bardzo szczegółowe informacje diagnostyczne
    Debug,   ///< Dane pomocnicze do debugowania
    Info,    ///< Standardowe informacje o działaniu aplikacji
    Warn,    ///< Ostrzeżenia o potencjalnych problemach
    Error,   ///< Błędy wymagające uwagi, ale nieprzerywające działania
    Fatal,   ///< Krytyczne błędy kończące działanie aplikacji
    Unknown, ///< Linia bez rozpoznanego poziomu (np. kontynuacja stack trace'a)
};

/// Pojedynczy sparsowany wpis z logu.
/// Używamy std::string_view (tzw. zero-copy): pola nie kopiują tekstu,
/// lecz wskazują na fragment oryginalnego bufora. Ten bufor musi żyć
/// tak długo, jak długo używamy obiektu LogEntry.
struct LogEntry {
    std::string_view timestamp;          ///< Znacznik czasu (pusty, jeśli brak)
    LogLevel level = LogLevel::Unknown;  ///< Rozpoznany poziom logu
    std::string_view message;            ///< Właściwa treść komunikatu
    std::string_view raw;                ///< Oryginalna, niezmieniona linia
};

/// Zamienia wartość enum LogLevel na czytelny tekst (np. LogLevel::Warn -> "WARN").
/// [[nodiscard]] ostrzega, jeśli wywołujący zignoruje zwróconą wartość.
[[nodiscard]] std::string_view to_string(LogLevel level) noexcept;

/// Próbuje rozpoznać poziom logu na podstawie tokenu (obsługuje nawiasy [] i aliasy).
/// Zwraca std::nullopt, jeśli token nie odpowiada żadnemu znanemu poziomowi.
[[nodiscard]] std::optional<LogLevel> parse_level(std::string_view token) noexcept;

/// Parsuje pojedynczą linię logu do struktury LogEntry bez alokacji pamięci.
[[nodiscard]] LogEntry parse_log_line(std::string_view line) noexcept;

} // namespace logsift