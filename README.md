# Evolving Large Life Engine (ELLE)

[![CI](https://github.com/Swimotter/evolving-large-life-engine/actions/workflows/ci.yml/badge.svg?branch=dev)](https://github.com/Swimotter/evolving-large-life-engine/actions/workflows/ci.yml)

The Evolving Large Life Engine, often referred to as Elle, is a highly performant C-style C++ engine designed to allow for highly performant large scale cellular automata.

## Building

### Prerequisites

- CMake 3.24+
- A C++20 compiler (MSVC 2019+, GCC 10+, or Clang 12+)
- clang-format and clang-tidy 23 (exactly; the format and tidy targets need major version 23)
- vcpkg (VCPKG_ROOT set to install folder)
- Internet connection for first build (vcpkg install)

### Git hooks

A pre-commit hook checks the formatting of staged C++ files with clang-format 23. Enable it once per clone:

```
git config core.hooksPath .githooks
```

If clang-format 23 is not found the check is skipped with a warning. Bypass the hook with `git commit --no-verify`.
