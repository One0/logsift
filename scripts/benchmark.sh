#!/usr/bin/env bash
set -euo pipefail

# Liczba linii w wygenerowanym pliku testowym (domyślnie 500 000).
LINE_COUNT="${1:-500000}"
TMP_LOG="$(mktemp /tmp/logsift_bench.XXXXXX.log)"

# Usuwamy plik tymczasowy po zakończeniu skryptu (również przy błędzie).
trap 'rm -f "$TMP_LOG"' EXIT

echo "1. Budowanie logsift w trybie Release..."
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build-release --parallel > /dev/null

echo "2. Generowanie pliku testowego (${LINE_COUNT} linii)..."
awk -v n="$LINE_COUNT" 'BEGIN {
    for (i = 1; i <= n; i++) {
        if (i % 10 == 0) {
            print "2026-12-23T01:00:00Z [ERROR] Auth failed for jan.kowalski@example.com token=secret_" i " Authorization: Bearer eyJhbGciOiJIUzI1NiJ9." i
        } else if (i % 4 == 0) {
            print "2026-12-23T01:00:00Z [WARN] Slow database query took " (i % 900) "ms"
        } else {
            print "2026-12-23T01:00:00Z [INFO] Handled request id=" i " status=200"
        }
    }
}' > "$TMP_LOG"

FILE_SIZE="$(du -h "$TMP_LOG" | cut -f1)"
echo "   Rozmiar pliku: ${FILE_SIZE}"

echo "3. Pomiar: filtrowanie (--level ERROR)"
time ./build-release/logsift --level ERROR "$TMP_LOG" > /dev/null

echo "4. Pomiar: filtrowanie + maskowanie sekretów (--level ERROR --mask-secrets)"
time ./build-release/logsift --level ERROR --mask-secrets "$TMP_LOG" > /dev/null

echo "Gotowe!"
