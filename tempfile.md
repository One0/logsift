Świetnie! W **Kroku 5** domkniemy repozytorium tak, aby wyglądało profesjonalnie na GitHubie — dodamy:

1. **GitHub Actions CI** (`.github/workflows/ci.yml`) — automatyczne budowanie, testy GoogleTest oraz sprawdzanie błędów pamięci i niezdefiniowanego zachowania (**AddressSanitizer + UBSan**).
2. **Prosty skrypt benchmarkowy** (`scripts/benchmark.sh`) — wygeneruje duży plik testowy i zmierzy wydajność `logsift` w trybie `Release`.
3. **Profesjonalny `README.md`** — opis projektu, przykłady użycia, budowanie, testy i architektura.

*(Jeśli jeszcze nie scommitowałeś Kroku 4, zrób to teraz jednym poleceniem: `git add -A && git commit -m "feat: add linear-time secret and email masking (--mask-secrets)" && git push`.)*

---

### Krok 5: CI, benchmark i dokumentacja (`cat << 'EOF'`)

#### 1. Utwórz katalogi i workflow GitHub Actions

```bash
mkdir -p .github/workflows scripts

cat << 'EOF' > .github/workflows/ci.yml
name: CI

# Pipeline uruchamia się automatycznie przy każdym pushu na 'main'
# oraz przy każdym Pull Requeście kierowanym do gałęzi 'main'.
on:
  push:
    branches: [ main ]
  pull_request:
    branches: [ main ]

jobs:
  # Job 1: Standardowe budowanie i testy jednostkowe na Linuxie i macOS.
  build-and-test:
    name: Build & Test (${{ matrix.os }})
    runs-on: ${{ matrix.os }}
    strategy:
      fail-fast: false
      matrix:
        os: [ ubuntu-latest, macos-latest ]

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Configure CMake (Release)
        run: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

      - name: Build project
        run: cmake --build build --config Release --parallel

      - name: Run unit tests
        run: ctest --test-dir build --output-on-failure

  # Job 2: Uruchomienie testów z sanitizerami (wykrywają wycieki pamięci,
  # odczyty poza zakresem tablicy oraz niezdefiniowane zachowanie w C++).
  sanitizers:
    name: ASan + UBSan (ubuntu-latest)
    runs-on: ubuntu-latest

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Configure CMake with AddressSanitizer and UBSan
        run: >
          cmake -S . -B build-san
          -DCMAKE_BUILD_TYPE=Debug
          -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"

      - name: Build with sanitizers
        run: cmake --build build-san --parallel

      - name: Run tests under sanitizers
        env:
          ASAN_OPTIONS: detect_leaks=1:halt_on_error=1
          UBSAN_OPTIONS: print_stacktrace=1:halt_on_error=1
        run: ctest --test-dir build-san --output-on-failure
EOF

```

#### 2. Dodaj prosty skrypt benchmarkowy

Skrypt buduje `logsift` w trybie `Release`, generuje tymczasowy plik z 500 000 liniami logów i mierzy czas przetwarzania.

```bash
cat << 'EOF' > scripts/benchmark.sh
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
awk -v n="$LINE_COUNT" 'BEGIN { for (i = 1; i <= n; i++) { if (i \% 10 == 0) { print "2026-12-23T01:00:00Z [ERROR] Auth failed for jan.kowalski@example.com token=secret_" i " Authorization: Bearer eyJhbGciOiJIUzI1NiJ9." i } else if (i \% 4 == 0) { print "2026-12-23T01:00:00Z [WARN] Slow database query took " (i \% 900) "ms" } else { print "2026-12-23T01:00:00Z [INFO] Handled request id=" i " status=200" } } }' > "$TMP_LOG"

FILE_SIZE="$(du -h "$TMP_LOG" | cut -f1)"
echo "   Rozmiar pliku: ${FILE_SIZE}"

echo "3. Pomiar: filtrowanie (--level ERROR)"
time ./build-release/logsift --level ERROR "$TMP_LOG" > /dev/null

echo "4. Pomiar: filtrowanie + maskowanie sekretów (--level ERROR --mask-secrets)"
time ./build-release/logsift --level ERROR --mask-secrets "$TMP_LOG" > /dev/null

echo "Gotowe!"
EOF

chmod +x scripts/benchmark.sh

```

#### 3. Utwórz `README.md`

```bash
cat << 'EOF' > README.md
# logsift

**Fast, zero-copy log analyzer and secret masker CLI written in modern C++20.**

`logsift` parses, filters, and redacts sensitive data from large log files or live `stdin` streams without relying on heavy regex engines or runtime dependencies.

## Features

- **Zero-copy log parsing** (`std::string_view`) supporting timestamps, bracketed/unbracketed levels, and aliases (`WARNING`, `ERR`, `CRITICAL`)
- **Level and text filtering** (`--level`, `--contains`, `-i / --ignore-case`)
- **Linear-time secret redaction** (`--mask-secrets`) for:
  - `Bearer <token>` authorization headers
  - Key-value secrets (`password`, `passwd`, `api_key`, `apikey`, `secret`, `token`) with `=` or `:`, including quoted JSON values
  - Email addresses (`[REDACTED_EMAIL]`)
- **Stream-friendly CLI** — reads from a file path or `stdin`
- **Strict quality gates** — `-Wall -Wextra -Wpedantic -Werror`, GoogleTest unit tests, and GitHub Actions CI with ASan + UBSan

## Requirements

- C++20 compatible compiler (`clang++` 14+, `g++` 11+, or MSVC)
- CMake 3.20+
- Git (used by CMake `FetchContent` to download GoogleTest)

## Build & Test

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure

```

## Usage

```text
Usage: logsift [options] [file]

Options:
  --level <LEVEL>     Minimum log level (TRACE, DEBUG, INFO, WARN, ERROR, FATAL)
  --contains <TEXT>   Show only lines containing TEXT
  -i, --ignore-case   Case-insensitive matching for --contains
  --mask-secrets      Redact Bearer tokens, secret values, and email addresses
  -h, --help          Show this help message

If no file is provided, logsift reads from stdin.

```

### Examples

Filter warnings and above from a file:

```bash
./build/logsift --level WARN app.log

```

Filter from `stdin` (case-insensitive) and redact secrets:

```bash
cat app.log | ./build/logsift --level ERROR --contains auth -i --mask-secrets

```

## Benchmark

Run the included benchmark script (generates 500,000 log lines by default):

```bash
./scripts/benchmark.sh

```

## Project Structure

```text
.
├── .github/workflows/ci.yml   # Build, test, and ASan/UBSan CI pipeline
├── include/logsift/           # Public C++20 headers
├── scripts/benchmark.sh       # Local performance benchmark script
├── src/                       # Core library and CLI entry point
└── tests/                     # GoogleTest unit test suite

```

## Roadmap

* [x] Zero-copy log line parser (`std::string_view`) + GoogleTest
* [x] CLI argument parsing and level/text filtering
* [x] Linear-time secret and email masking (`--mask-secrets`)
* [x] GitHub Actions CI (Linux/macOS + ASan/UBSan)
* [ ] Memory-mapped file I/O (`mmap`) and multithreaded chunk processing
* [ ] JSON Lines structured log parser
* [ ] Summary statistics mode (top errors, level counts)
EOF

```

#### 4. Uruchom benchmark, zrób commit i wypchnij na GitHub
```bash
./scripts/benchmark.sh

```

Jeśli wszystko działa i chcesz wypchnąć całość na GitHub:

```bash
git add .github/workflows/ci.yml scripts/benchmark.sh README.md
git commit -m "chore: add GitHub Actions CI with sanitizers, benchmark script, and README"
git push

```

Po pushu wejdź w zakładkę **Actions** na GitHubie — zobaczysz zielone checki dla Linuxa, macOS oraz testów pod AddressSanitizerem i UBSanem. Daj znać, jakie czasy wypluł `./scripts/benchmark.sh` i czy przechodzimy do kolejnego etapu z roadmapy (np. **`mmap`**, **wielowątkowość** albo **statystyki logów**)!