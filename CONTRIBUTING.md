# Contributing to logsift

Thanks for your interest in contributing to `logsift`!

## Prerequisites

- C++20 compatible compiler (`clang++` 14+, `g++` 11+, or MSVC)
- CMake 3.20+
- Git
- Optional: `clang-format` and `clang-tidy`

## Development Setup

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure

```

## Code Quality Checklist

Before opening a pull request:

1. **Format your code** using the repository `.clang-format`:
```bash
clang-format -i include/logsift/*.hpp src/*.cpp tests/*.cpp

```


2. **Keep compiler warnings at zero** (`-Wall -Wextra -Wpedantic -Werror`).
3. **Add or update unit tests** in `tests/` for every new feature or bug fix.
4. **Verify under sanitizers** when touching parsing, memory mapping, or threading:
```bash
cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build-san --parallel
ctest --test-dir build-san --output-on-failure

```



## Commit Style

Use concise [Conventional Commits](https://www.conventionalcommits.org/):

* `feat:` — new user-facing feature
* `fix:` — bug fix
* `perf:` — performance improvement
* `test:` — adding or updating tests
* `docs:` — documentation changes
* `chore:` — tooling, CI, or repository maintenance
