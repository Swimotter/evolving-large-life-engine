#pragma once

#include "core/platform.hpp"

#include <stdarg.h>
#include <stdint.h>

namespace elle::core
{

/// @brief The possible log levels
enum class LogLevel : uint8_t
{
  Debug,
  Info,
  Warn,
  Error,
  Count,
};

/// @brief Config settings for the logger
struct LogConfig
{
  const char *dir           = nullptr;
  long        max_file_size = 10 * 1024 * 1024;
};

#ifdef NDEBUG
constexpr LogLevel LOG_MIN_LEVEL = LogLevel::Info;
#else
constexpr LogLevel LOG_MIN_LEVEL = LogLevel::Debug;
#endif

/// @brief Starts the logger's writer thread
/// @param config Config settings to init the logger
/// @note Calling it again while running does nothing. It can be called after log_close. The context stack is only reset
/// for calling thread
/// @warning Not thread-safe with the other log functions. Call log_init and log_close from one thread while no other
/// thread is logging, e.g. at startup before workers exist and at shutdown after they have joined
void log_init(const LogConfig &config = {});
/// @brief Pushes a context onto the context stack
/// @param name The context to push. Stored by pointer and read later by the writer thread, so it must stay valid until
/// log_close returns (use a string literal)
void log_push_context(const char *name);
/// @brief Pops a context from the context stack
void log_pop_context();
/// @brief Logs a formatted message at a LogLevel
/// @param level The LogLevel to log at
/// @param fmt A format string
/// @param ... The parameters for fmt
void log_msg(LogLevel level, ELLE_PRINTF_FORMAT_STRING const char *fmt, ...) ELLE_PRINTF_FORMAT(2, 3);
/// @brief Logs a formatted message at a LogLevel in a given context
/// @param level The LogLevel to log at
/// @param context The context to log in. Must stay valid until log_close returns (see log_push_context)
/// @param fmt A format string
/// @param ... The parameters for fmt
void log_msg_context(
    LogLevel level, const char *context, ELLE_PRINTF_FORMAT_STRING const char *fmt, ...
) ELLE_PRINTF_FORMAT(3, 4);
/// @brief Logs a formatted message at a LogLevel in a given context
/// @param level The LogLevel to log at
/// @param context The context to log in. Must stay valid until log_close returns (see log_push_context)
/// @param fmt A format string
/// @param args The parameters for fmt
void log_vmsg_context(
    LogLevel level, const char *context, ELLE_PRINTF_FORMAT_STRING const char *fmt, va_list args
) ELLE_PRINTF_FORMAT(3, 0);
/// @brief Closes the logger
/// @warning Same threading rule as log_init: no other thread may be logging
void log_close();

/// @brief Returns log_dir
/// @note Empty before first log_init
const char *log_get_dir();

} // namespace elle::core

#define ELLE_LOG_AT(level, ...)                                                                                        \
  do                                                                                                                   \
  {                                                                                                                    \
    if constexpr ((level) >= elle::core::LOG_MIN_LEVEL)                                                                \
      elle::core::log_msg((level), __VA_ARGS__);                                                                       \
  } while (0)
#define LOG_DEBUG(...) ELLE_LOG_AT(elle::core::LogLevel::Debug, __VA_ARGS__)
#define LOG_INFO(...)  ELLE_LOG_AT(elle::core::LogLevel::Info, __VA_ARGS__)
#define LOG_WARN(...)  ELLE_LOG_AT(elle::core::LogLevel::Warn, __VA_ARGS__)
#define LOG_ERROR(...) ELLE_LOG_AT(elle::core::LogLevel::Error, __VA_ARGS__)
