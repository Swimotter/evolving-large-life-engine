#pragma once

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

#ifdef NDEBUG
constexpr LogLevel LOG_MIN_LEVEL = LogLevel::Info;
#else
constexpr LogLevel LOG_MIN_LEVEL = LogLevel::Debug;
#endif

/// @brief Starts the logger's writer thread
/// @note Should only be called once at startup
void log_init();
/// @brief Pushes a context onto the context stack
/// @param name The context to push
void log_push_context(const char *name);
/// @brief Pops a context from the context stack
void log_pop_context();
/// @brief Logs a formatted message at a LogLevel
/// @param level The LogLevel to log at
/// @param fmt A format string
/// @param ... The parameters for fmt
void log_msg(LogLevel level, const char *fmt, ...);
/// @brief Logs a formatted message at a LogLevel in a given context
/// @param level The LogLevel to log at
/// @param context The context to log in
/// @param fmt A format string
/// @param ... The parameters for fmt
void log_msg_context(LogLevel level, const char *context, const char *fmt, ...);
/// @brief Logs a formatted message at a LogLevel in a given context
/// @param level The LogLevel to log at
/// @param context The context to log in
/// @param fmt A format string
/// @param args The parameters for fmt
void log_vmsg_context(LogLevel level, const char *context, const char *fmt, va_list args);
/// @brief Closes the logger
void log_close();

template <LogLevel Level, typename... Args>
  requires(Level >= LOG_MIN_LEVEL)
inline void log(const char *fmt, Args &&...args)
{
  log_msg(Level, fmt, args...);
}

template <LogLevel Level, typename... Args>
  requires(Level < LOG_MIN_LEVEL)
inline void log(const char *, Args &&...)
{
}

#define LOG_DEBUG(fmt, ...) elle::core::log<elle::core::LogLevel::Debug>(fmt, ##__VA_ARGS__)
#define LOG_INFO(fmt, ...)  elle::core::log<elle::core::LogLevel::Info>(fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...)  elle::core::log<elle::core::LogLevel::Warn>(fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) elle::core::log<elle::core::LogLevel::Error>(fmt, ##__VA_ARGS__)

} // namespace elle::core
