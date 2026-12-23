#include "logsift/filter.hpp"
#include "logsift/log_entry.hpp"
#include "logsift/masker.hpp"
#include "logsift/stats.hpp"

#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

namespace {

/// Wyświetla krótką instrukcję użycia programu.
void print_usage(std::ostream& out) {
    out << "Usage: logsift [options] [file]\n"
        << "\n"
        << "Options:\n"
        << "  --level <LEVEL>     Minimum log level (TRACE, DEBUG, INFO, WARN, ERROR, FATAL)\n"
        << "  --contains <TEXT>   Show only lines containing TEXT\n"
        << "  -i, --ignore-case   Case-insensitive matching for --contains\n"
        << "  --mask-secrets      Redact Bearer tokens, secret values, and email addresses\n"
        << "  --stats             Print summary statistics instead of raw log lines\n"
        << "  -h, --help          Show this help message\n"
        << "\n"
        << "If no file is provided, logsift reads from stdin.\n";
}

/// Przetwarza strumień wejściowy (plik lub stdin) linia po linii.
/// W trybie normalnym wypisuje dopasowane linie; w trybie '--stats' zlicza statystyki
/// i na końcu wypisuje zwięzłe podsumowanie.
void process_stream(std::istream& input, std::ostream& output,
                    const logsift::FilterOptions& options, bool mask, bool stats_mode) {
    logsift::LogStats stats;
    std::string line;

    while (std::getline(input, line)) {
        // Na plikach z Windows końcówka linii może mieć '\r' — usuwamy ją dla spójności.
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        const logsift::LogEntry entry = logsift::parse_log_line(line);
        if (!logsift::matches_filter(entry, options)) {
            continue;
        }

        if (stats_mode) {
            if (mask) {
                stats.record(entry.level, logsift::mask_secrets(entry.message));
            } else {
                stats.record(entry.level, entry.message);
            }
            continue;
        }

        if (mask) {
            output << logsift::mask_secrets(entry.raw) << '\n';
        } else {
            output << entry.raw << '\n';
        }
    }

    if (stats_mode) {
        stats.print(output);
    }
}

} // namespace

int main(int argc, char* argv[]) {
    logsift::FilterOptions options;
    bool mask = false;
    bool stats_mode = false;
    std::string file_path;

    // Prosta pętla parsująca argumenty wiersza poleceń.
    // Zaczynamy od i = 1, bo argv[0] to nazwa uruchomionego programu.
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];

        if (arg == "-h" || arg == "--help") {
            print_usage(std::cout);
            return 0;
        }
        if (arg == "-i" || arg == "--ignore-case") {
            options.ignore_case = true;
            continue;
        }
        if (arg == "--mask-secrets") {
            mask = true;
            continue;
        }
        if (arg == "--stats") {
            stats_mode = true;
            continue;
        }
        if (arg == "--level") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --level requires a value\n";
                return 1;
            }
            const std::string_view level_arg = argv[++i];
            const auto parsed_level = logsift::parse_level(level_arg);
            if (!parsed_level.has_value()) {
                std::cerr << "Error: unknown log level '" << level_arg << "'\n";
                return 1;
            }
            options.min_level = *parsed_level;
            continue;
        }
        if (arg == "--contains") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --contains requires a value\n";
                return 1;
            }
            options.contains = argv[++i];
            continue;
        }
        if (arg.starts_with("-")) {
            std::cerr << "Error: unknown option '" << arg << "'\n";
            return 1;
        }
        if (!file_path.empty()) {
            std::cerr << "Error: multiple input files are not supported yet\n";
            return 1;
        }
        file_path = arg;
    }

    // Tryb 1: czytanie ze standardowego wejścia (np. z potoku `|`).
    if (file_path.empty()) {
        process_stream(std::cin, std::cout, options, mask, stats_mode);
        return 0;
    }

    // Tryb 2: czytanie z pliku wskazanego przez użytkownika.
    std::ifstream file(file_path);
    if (!file.is_open()) {
        std::cerr << "Error: could not open file '" << file_path << "'\n";
        return 1;
    }

    process_stream(file, std::cout, options, mask, stats_mode);
    return 0;
}
