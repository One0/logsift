# logsift

[![CI](https://github.com/One0/logsift/actions/workflows/ci.yml/badge.svg)](https://github.com/One0/logsift/actions/workflows/ci.yml)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![License](https://img.shields.io/badge/License-Apache_2.0-green.svg)](LICENSE)

**Fast, zero-copy log analyzer and secret masker CLI written in modern C++20.**

`logsift` parses, filters, summarizes, and redacts sensitive data from large log files or live `stdin` streams without relying on heavy regex engines or runtime dependencies.

## Features

- **Zero-copy log parsing** (`std::string_view`) supporting plain text and **JSON Lines** (`timestamp`/`time`/`ts`, `level`/`lvl`/`severity`, `message`/`msg`/`error`)
- **Level and text filtering** (`--level`, `--contains`, `-i / --ignore-case`)
- **Linear-time secret redaction** (`--mask-secrets`) for:
  - `Bearer <token>` authorization headers
  - Key-value secrets (`password`, `passwd`, `api_key`, `apikey`, `secret`, `token`) with `=` or `:`, including quoted JSON values
  - Email addresses (`[REDACTED_EMAIL]`)
- **Summary statistics** (`--stats`) with level breakdown and top recurring errors (`ERROR` / `FATAL`)
- **Memory-mapped I/O (`mmap`) + multithreading** (`--threads <N>`) for fast processing of large files in original line order
- **Stream-friendly CLI** — reads from a file path or `stdin`
- **Strict quality gates** — `-Wall -Wextra -Wpedantic -Werror`, 28 GoogleTest unit tests, and GitHub Actions CI with ASan + UBSan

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
  --stats             Print summary statistics instead of raw log lines
  --threads <N>       Number of worker threads for file input (0 = auto)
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

Generate a summary report with redacted secrets:

```bash
./build/logsift --stats --mask-secrets app.log

```

## Benchmark

Run the included benchmark script (generates 500,000 log lines by default):

```bash
./scripts/benchmark.sh

```

### Sample Results (Apple Silicon, Release build, 500,000 lines / 34 MB)

| Mode | Single-threaded (`std::getline`) | `mmap` + multithreaded | Speedup |
| --- | --- | --- | --- |
| `--level ERROR` | `0.069 s` (~493 MB/s) | **`0.012 s`** (~2.8 GB/s) | **~5.8x** |
| `--level ERROR --mask-secrets` | `0.130 s` (~262 MB/s) | **`0.021 s`** (~1.6 GB/s) | **~6.2x** |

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
* [x] Summary statistics mode (`--stats`)
* [x] JSON Lines structured log parser
* [x] Memory-mapped file I/O (`mmap`) and multithreaded chunk processing (`--threads`)
