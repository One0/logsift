#include "logsift/filter.hpp"
#include "logsift/log_entry.hpp"
#include "logsift/mapped_file.hpp"
#include "logsift/masker.hpp"
#include "logsift/processor.hpp"
#include "logsift/stats.hpp"

#include <charconv>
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
        << "  --threads <N>       Number of worker threads for file input (0 = auto)\n"
        << "  -h, --help          Show this help message\n"
        << "\n"
        << "If no file is provided, logsift reads from stdin.\n";
}

/// Bezpiecznie parsuje dodatnią liczbę całkowitą (np. dla flagi --threads).
[[nodiscard]] bool parse_thread_count(std::string_view text, std::size_t& out_value) noexcept {
    if (text.empty()) {
        return false;
    }
    std::size_t parsed = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (ec != std::errc{} || ptr != text.data() + text.size()) {
        return false;
    }
    out_value = parsed;
    return true;
}

/// Strumieniowe przetwarzanie dla stdin (gdy nie znamy rozmiaru danych z góry).
void process_stream(std::istream& input, std::ostream& output,
                    const logsift::ProcessOptions& options) {
    logsift::LogStats stats;
    std::string line;

    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        const logsift::LogEntry entry = logsift::parse_log_line(line);
        if (!logsift::matches_filter(entry, options.filter)) {
            continue;
        }

        if (options.stats_mode) {
            if (options.mask_secrets) {
                stats.record(entry.level, logsift::mask_secrets(entry.message));
            } else {
                stats.record(entry.level, entry.message);
            }
            continue;
        }

        if (options.mask_secrets) {
            output << logsift::mask_secrets(entry.raw) << '\n';
        } else {
            output << entry.raw << '\n';
        }
    }

    if (options.stats_mode) {
        stats.print(output);
    }
}

} // namespace

int main(int argc, char* argv[]) {
    // Wyłączamy synchronizację iostream ze stdio, co przyspiesza wypisywanie dużych wyników.
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(nullptr);

    logsift::ProcessOptions options;
    std::string file_path;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];

        if (arg == "-h" || arg == "--help") {
            print_usage(std::cout);
            return 0;
        }
        if (arg == "-i" || arg == "--ignore-case") {
            options.filter.ignore_case = true;
            continue;
        }
        if (arg == "--mask-secrets") {
            options.mask_secrets = true;
            continue;
        }
        if (arg == "--stats") {
            options.stats_mode = true;
            continue;
        }
        if (arg == "--threads") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --threads requires a value\n";
                return 1;
            }
            const std::string_view value = argv[++i];
            if (!parse_thread_count(value, options.threads)) {
                std::cerr << "Error: invalid thread count '" << value << "'\n";
                return 1;
            }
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
            options.filter.min_level = *parsed_level;
            continue;
        }
        if (arg == "--contains") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --contains requires a value\n";
                return 1;
            }
            options.filter.contains = argv[++i];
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
        process_stream(std::cin, std::cout, options);
        return 0;
    }

    // Tryb 2: mapowanie pliku w pamięci (mmap) + wielowątkowe przetwarzanie.
    logsift::MappedFile mapped;
    if (!mapped.open(file_path)) {
        std::cerr << "Error: could not open file '" << file_path << "': " << mapped.error_message()
                  << '\n';
        return 1;
    }

    logsift::process_buffer(mapped.data(), std::cout, options);
    return 0;
}
