#include "logsift/processor.hpp"

#include "logsift/log_entry.hpp"
#include "logsift/masker.hpp"
#include "logsift/stats.hpp"

#include <algorithm>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace logsift {

namespace {

/// Minimalny rozmiar bufora, dla którego opłaca się uruchamiać wiele wątków (1 MiB).
constexpr std::size_t kMinParallelBytes = 1024U * 1024U;

/// Dzieli bufor na maksymalnie 'num_chunks' niepuste fragmenty wyrównane do '\n',
/// dzięki czemu żadna linia logu nie zostanie przecięta między dwa wątki.
[[nodiscard]] std::vector<std::string_view> split_into_chunks(std::string_view content,
                                                              std::size_t num_chunks) {
    std::vector<std::string_view> chunks;
    if (content.empty()) {
        return chunks;
    }

    const std::size_t chunk_count = std::max<std::size_t>(1, num_chunks);
    if (chunk_count == 1) {
        chunks.push_back(content);
        return chunks;
    }

    const std::size_t target_size = content.size() / chunk_count;
    std::size_t start = 0;

    while (start < content.size()) {
        std::size_t end = std::min(start + target_size, content.size());

        // Jeśli nie jesteśmy na końcu pliku, przesuwamy granicę do najbliższego '\n',
        // żeby nie przeciąć linii w połowie.
        if (end < content.size()) {
            const std::size_t next_nl = content.find('\n', end);
            if (next_nl == std::string_view::npos) {
                end = content.size();
            } else {
                end = next_nl + 1;
            }
        }

        if (end > start) {
            chunks.push_back(content.substr(start, end - start));
        }
        start = end;
    }

    return chunks;
}

/// Przetwarza pojedynczy fragment tekstu (wywoływane w osobnym wątku).
/// Wynik trafia do lokalnego bufora tekstowego albo lokalnego LogStats (brak blokad/mutexów).
void process_chunk(std::string_view chunk, const ProcessOptions& options, std::string& out_buffer,
                   LogStats& out_stats) {
    std::size_t pos = 0;
    while (pos < chunk.size()) {
        const std::size_t nl_pos = chunk.find('\n', pos);
        const std::size_t line_end = (nl_pos == std::string_view::npos) ? chunk.size() : nl_pos;

        std::string_view line = chunk.substr(pos, line_end - pos);
        // Usuwamy ewentualne '\r' z końcówek linii Windows (CRLF).
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }

        pos = (nl_pos == std::string_view::npos) ? chunk.size() : (nl_pos + 1);

        const LogEntry entry = parse_log_line(line);
        if (!matches_filter(entry, options.filter)) {
            continue;
        }

        if (options.stats_mode) {
            if (options.mask_secrets) {
                out_stats.record(entry.level, mask_secrets(entry.message));
            } else {
                out_stats.record(entry.level, entry.message);
            }
            continue;
        }

        if (options.mask_secrets) {
            out_buffer.append(mask_secrets(entry.raw));
        } else {
            out_buffer.append(entry.raw);
        }
        out_buffer.push_back('\n');
    }
}

/// Ustala docelową liczbę wątków roboczych.
[[nodiscard]] std::size_t resolve_thread_count(std::size_t content_size,
                                               std::size_t requested_threads) noexcept {
    if (content_size < kMinParallelBytes) {
        return 1;
    }
    if (requested_threads > 0) {
        return requested_threads;
    }
    const unsigned int hw = std::thread::hardware_concurrency();
    return hw > 0 ? static_cast<std::size_t>(hw) : 1U;
}

} // namespace

void process_buffer(std::string_view content, std::ostream& output, const ProcessOptions& options) {
    if (content.empty()) {
        if (options.stats_mode) {
            LogStats empty_stats;
            empty_stats.print(output);
        }
        return;
    }

    const std::size_t num_threads = resolve_thread_count(content.size(), options.threads);
    const std::vector<std::string_view> chunks = split_into_chunks(content, num_threads);

    // Ścieżka szybka: dla 1 fragmentu nie tworzymy żadnych dodatkowych wątków.
    if (chunks.size() == 1) {
        std::string out_buffer;
        LogStats stats;
        process_chunk(chunks[0], options, out_buffer, stats);
        if (options.stats_mode) {
            stats.print(output);
        } else {
            output.write(out_buffer.data(), static_cast<std::streamsize>(out_buffer.size()));
        }
        return;
    }

    std::vector<std::string> chunk_outputs(chunks.size());
    std::vector<LogStats> chunk_stats(chunks.size());
    std::vector<std::thread> workers;
    workers.reserve(chunks.size());

    for (std::size_t i = 0; i < chunks.size(); ++i) {
        workers.emplace_back([&, i]() {
            process_chunk(chunks[i], options, chunk_outputs[i], chunk_stats[i]);
        });
    }

    for (std::thread& worker : workers) {
        worker.join();
    }

    // Łączymy wyniki w oryginalnej kolejności fragmentów.
    if (options.stats_mode) {
        LogStats total;
        for (const LogStats& part : chunk_stats) {
            total.merge(part);
        }
        total.print(output);
    } else {
        for (const std::string& part : chunk_outputs) {
            if (!part.empty()) {
                output.write(part.data(), static_cast<std::streamsize>(part.size()));
            }
        }
    }
}

} // namespace logsift
