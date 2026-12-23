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

### Sample Results (Apple Silicon, Release build, 500,000 lines / 34 MB)

| Mode | Wall time | Approx. throughput |
|---|---|---|
| `--level ERROR` | `0.069 s` | ~493 MB/s |
| `--level ERROR --mask-secrets` | `0.130 s` | ~262 MB/s |
