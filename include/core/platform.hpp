#pragma once

// Platform
#if defined(_WIN32)
#define ELLE_PLATFORM_WINDOWS 1
#define ELLE_PLATFORM_LINUX   0
#define ELLE_PLATFORM_MAC     0
#elif defined(__linux__)
#define ELLE_PLATFORM_WINDOWS 0
#define ELLE_PLATFORM_LINUX   1
#define ELLE_PLATFORM_MAC     0
#elif defined(__APPLE__)
#define ELLE_PLATFORM_WINDOWS 0
#define ELLE_PLATFORM_LINUX   0
#define ELLE_PLATFORM_MAC     1
#else
#error "Unsupported platform"
#endif

// Compiler
#if defined(__clang__)
#define ELLE_COMPILER_CLANG 1
#define ELLE_COMPILER_GCC   0
#define ELLE_COMPILER_MSVC  0
#elif defined(__GNUC__)
#define ELLE_COMPILER_CLANG 0
#define ELLE_COMPILER_GCC   1
#define ELLE_COMPILER_MSVC  0
#elif defined(_MSC_VER)
#define ELLE_COMPILER_CLANG 0
#define ELLE_COMPILER_GCC   0
#define ELLE_COMPILER_MSVC  1
#else
#error "Unsupported compiler"
#endif

// Format macros
#if ELLE_COMPILER_MSVC
#include <sal.h>
#define ELLE_PRINTF_FORMAT(fmt_index, args_index)
#define ELLE_PRINTF_FORMAT_STRING _Printf_format_string_
#else
#include <stdio.h>
#if defined(__MINGW_PRINTF_FORMAT)
#define ELLE_PRINTF_ARCHETYPE __MINGW_PRINTF_FORMAT
#else
#define ELLE_PRINTF_ARCHETYPE __printf__
#endif
#define ELLE_PRINTF_FORMAT(fmt_index, args_index)                                                                      \
  __attribute__((__format__(ELLE_PRINTF_ARCHETYPE, fmt_index, args_index)))
#define ELLE_PRINTF_FORMAT_STRING
#endif
