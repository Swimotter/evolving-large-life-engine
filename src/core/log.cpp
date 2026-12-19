#include "core/log.hpp"

#include "core/platform.hpp"

#include <atomic>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <utility>

#if ELLE_PLATFORM_WINDOWS
#include <process.h>
#include <windows.h>
#else
#include <pthread.h>
#endif

namespace elle::core
{

namespace
{

constexpr int MAX_CONTEXT_DEPTH = 15;
constexpr int MAX_LOG_SIZE      = 10 * 1024 * 1024;
constexpr int MAX_LOG_INDEX     = 1000;
constexpr int MSG_MAX_SIZE      = 1024;
constexpr int MSG_QUEUE_MAX     = 4096;
static_assert((MSG_QUEUE_MAX & (MSG_QUEUE_MAX - 1)) == 0, "MSG_QUEUE_MAX must be a power of two");

constexpr const char TIMESTAMP_FORMAT[] = {"%H:%M:%S"};
constexpr const char FILENAME_FORMAT[]  = {"%Y-%m-%d"};

constexpr const char *LEVEL_STRINGS[static_cast<int>(LogLevel::Count)] = {"DEBUG", "INFO", "WARN", "ERROR"};

thread_local const char *context_stack[MAX_CONTEXT_DEPTH];
thread_local int         context_depth = 0;

struct LogEntry
{
  LogLevel    level;
  time_t      timestamp;
  const char *context;
  uint32_t    length;
  char        message[MSG_MAX_SIZE];
};

struct Slot
{
  std::atomic<size_t> sequence;
  LogEntry            entry = {};
};

Slot                slots[MSG_QUEUE_MAX];
std::atomic<size_t> enqueue_pos{0};
std::atomic<size_t> dequeue_pos{0};

void queue_init()
{
  for (size_t i = 0; i < MSG_QUEUE_MAX; i++)
  {
    slots[i].sequence.store(i, std::memory_order_relaxed);
  }
}

bool queue_try_push(const LogEntry &e)
{
  size_t pos  = enqueue_pos.load(std::memory_order_relaxed);
  Slot  *slot = nullptr;
  while (true)
  {
    slot          = &slots[pos & (MSG_QUEUE_MAX - 1)];
    size_t   seq  = slot->sequence.load(std::memory_order_acquire);
    intptr_t diff = static_cast<intptr_t>(seq) - static_cast<intptr_t>(pos);

    if (diff == 0)
    {
      if (enqueue_pos.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed))
      {
        break;
      }
    }
    // Queue full, drop message
    else if (diff < 0)
    {
      return false;
    }
    else
    {
      pos = enqueue_pos.load(std::memory_order_relaxed);
    }
  }

  slot->entry = e;
  slot->sequence.store(pos + 1, std::memory_order_release);

  return true;
}

bool queue_try_pop(LogEntry &out)
{
  size_t pos  = dequeue_pos.load(std::memory_order_relaxed);
  Slot  *slot = nullptr;

  while (true)
  {
    slot          = &slots[pos & (MSG_QUEUE_MAX - 1)];
    size_t   seq  = slot->sequence.load(std::memory_order_acquire);
    intptr_t diff = static_cast<intptr_t>(seq) - static_cast<intptr_t>(pos + 1);

    if (diff == 0)
    {
      if (dequeue_pos.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed))
      {
        break;
      }
    }
    // Queue empty
    else if (diff < 0)
    {
      return false;
    }
    else
    {
      pos = dequeue_pos.load(std::memory_order_relaxed);
    }
  }

  out = slot->entry;
  slot->sequence.store(pos + MSG_QUEUE_MAX, std::memory_order_release);

  return true;
}

bool  log_open_failed = false;
char  filename[32];
char  log_path[512];
int   log_index    = 1;
FILE *log_file     = nullptr;
long  current_size = 0;

std::atomic<bool> running{false};

#if ELLE_PLATFORM_WINDOWS
HANDLE writer_thread = nullptr;
#else
pthread_t writer_thread;
bool      writer_thread_valid = false;
#endif

void sleep_ms(int ms)
{
#if ELLE_PLATFORM_WINDOWS
  Sleep(ms);
#else
  struct timespec ts = {};
  ts.tv_sec          = ms / 1000;
  ts.tv_nsec         = static_cast<long>(ms % 1000) * 1000000L;
  nanosleep(&ts, nullptr);
#endif
}

bool get_time(time_t raw, struct tm *t)
{
#if ELLE_PLATFORM_WINDOWS
  return (localtime_s(t, &raw) == 0);
#else
  return (localtime_r(&raw, t) != nullptr);
#endif
}

void get_formatted_time(time_t raw, char *time_buf, const int size)
{
  struct tm t = {};
  if (get_time(raw, &t))
  {
    strftime(time_buf, size, TIMESTAMP_FORMAT, &t);
  }
  else
  {
    snprintf(time_buf, size, "??:??:??");
  }
}

void log_open_file()
{
  if (log_open_failed)
  {
    return;
  }

  time_t    now = time(nullptr);
  struct tm t   = {};
  if (!get_time(now, &t))
  {
    log_open_failed = true;
    return;
  }

  char date[16];
  strftime(date, sizeof(date), FILENAME_FORMAT, &t);

  char base_path[512] = "";
#if ELLE_PLATFORM_WINDOWS
  // Get full executable path
  if (GetModuleFileNameA(nullptr, base_path, sizeof(base_path)) == 0)
  {
    log_open_failed = true;
    return;
  }

  // Truncate after final backslash
  char *last_backslash = strrchr(base_path, '\\');
  if (last_backslash != nullptr)
  {
    *(last_backslash + 1) = '\0';
  }
  size_t len = strlen(base_path);
  snprintf(base_path + len, sizeof(base_path) - len, "logs/");

  if (!CreateDirectoryA(base_path, nullptr))
  {
    DWORD e = GetLastError();
    if (e != ERROR_ALREADY_EXISTS)
    {
      log_open_failed = true;
      return;
    }
  }
#elif ELLE_PLATFORM_LINUX
// TODO: implement linux /proc/self/exe readlink to get path
// TODO: make this work for mac at some point
#endif
  for (; log_index < MAX_LOG_INDEX; log_index++)
  {
    snprintf(filename, sizeof(filename), "%s_%d.txt", date, log_index);
    int n = snprintf(log_path, sizeof(log_path), "%s%s", base_path, filename);
    if (n < 0 || std::cmp_greater_equal(n, sizeof(log_path)))
    {
      fprintf(stderr, "[log] log path too long\n");
      log_open_failed = true;
      return;
    }

    struct stat st = {};
    if (stat(log_path, &st) != 0)
    {
      break;
    }
  }

  if (log_index >= MAX_LOG_INDEX)
  {
    fprintf(stderr, "[log] no free log file index for %s\n", date);
    log_open_failed = true;
    return;
  }

  current_size = 0;

#if ELLE_PLATFORM_WINDOWS
  errno_t err = fopen_s(&log_file, log_path, "ab");
  if (err != 0 || !log_file)
#else
  log_file = fopen(log_path, "ab");
  if (!log_file)
#endif
  {
    fprintf(stderr, "[log] failed to open: %s\n", log_path);
    log_file        = nullptr;
    log_open_failed = true;
    return;
  }

  setvbuf(log_file, nullptr, _IOFBF, 64 * 1024);
}

void log_rotate_if_needed()
{
  if (current_size < MAX_LOG_SIZE)
  {
    return;
  }

  fclose(log_file);
  log_file = nullptr;
  log_index++;

  log_open_file();
}

void write_entry(const LogEntry &e)
{
  if (!log_file)
  {
    log_open_file();
  }
  // Check if file failed to open
  if (!log_file)
  {
    return;
  }

  char time_buf[16];
  get_formatted_time(e.timestamp, time_buf, sizeof(time_buf));

  char line[MSG_MAX_SIZE + 96];
  int  n = snprintf(
      line, sizeof(line), "[%s] [%s/%s]: %.*s\n", time_buf, e.context ? e.context : "Global",
      LEVEL_STRINGS[static_cast<int>(e.level)], e.length, e.message
  );

  if (n < 0)
  {
    return;
  }

  if (std::cmp_greater_equal(n, sizeof(line)))
  {
    n           = static_cast<int>(sizeof(line)) - 1;
    line[n - 1] = '\n';
  }

  size_t written = fwrite(line, 1, n, log_file);
  current_size += static_cast<long>(written);

  log_rotate_if_needed();
}

void writer_loop()
{
  LogEntry entry = {};
  while (running.load(std::memory_order_relaxed))
  {
    bool drained_any = false;
    while (queue_try_pop(entry))
    {
      write_entry(entry);
      drained_any = true;
    }

    if (drained_any)
    {
      if (log_file)
      {
        fflush(log_file);
      }
    }
    // Sleep instead of taking cycles
    else
    {
      sleep_ms(2);
    }
  }

  // Flush all messages on shutdown
  while (queue_try_pop(entry))
  {
    write_entry(entry);
  }
  if (log_file)
  {
    fflush(log_file);
  }
}

const char *log_get_context()
{
  return context_depth == 0 ? nullptr : context_stack[context_depth - 1];
}

#if ELLE_PLATFORM_WINDOWS
unsigned __stdcall writer_thread_trampoline(void * /*arg*/)
{
  writer_loop();
  return 0;
}
#else
void *writer_thread_trampoline(void * /*arg*/)
{
  writer_loop();
  return nullptr;
}
#endif

} // namespace

void log_init()
{
  queue_init();
  running.store(true, std::memory_order_relaxed);

#if ELLE_PLATFORM_WINDOWS
  writer_thread = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, writer_thread_trampoline, nullptr, 0, nullptr));
  if (!writer_thread)
  {
    fprintf(stderr, "[log] failed to start writer thread\n");
    running.store(false, std::memory_order_relaxed);
  }
#else
  if (pthread_create(&writer_thread, nullptr, writer_thread_trampoline, nullptr) != 0)
  {
    fprintf(stderr, "[log] failed to start writer thread\n");
    running.store(false, std::memory_order_relaxed);
    return;
  }
  writer_thread_valid = true;
#endif
}

void log_push_context(const char *name)
{
  if (context_depth == MAX_CONTEXT_DEPTH)
  {
    log_msg_context(LogLevel::Warn, "Logger", "Max context depth exceeded, context ignored");
    return;
  }
  context_stack[context_depth++] = name;
}

void log_pop_context()
{
  if (context_depth == 0)
  {
    log_msg_context(LogLevel::Warn, "Logger", "Attempted to pop context when none present");
    return;
  }
  context_stack[--context_depth] = nullptr;
}

void log_msg(LogLevel level, const char *fmt, ...)
{
  va_list args; // NOLINT(cppcoreguidelines-init-variables)
  va_start(args, fmt);
  log_vmsg_context(level, log_get_context(), fmt, args);
  va_end(args);
}

void log_msg_context(LogLevel level, const char *context, const char *fmt, ...)
{
  va_list args; // NOLINT(cppcoreguidelines-init-variables)
  va_start(args, fmt);
  log_vmsg_context(level, context, fmt, args);
  va_end(args);
}

void log_vmsg_context(LogLevel level, const char *context, const char *fmt, va_list args)
{
  // Unreachable if using macro calls
  if (level < LOG_MIN_LEVEL)
  {
    return;
  }

  LogEntry e  = {};
  e.level     = level;
  e.timestamp = time(nullptr);
  e.context   = context;

  int n = vsnprintf(e.message, sizeof(e.message), fmt, args);
  if (n < 0)
  {
    e.length = 0;
  }
  else
  {
    e.length = static_cast<uint32_t>(static_cast<size_t>(n) < sizeof(e.message) ? n : sizeof(e.message) - 1);
  }

  // Messages can be dropped if queue full
  queue_try_push(e);
}

void log_close()
{
  if (!running.exchange(false, std::memory_order_relaxed))
  {
    return;
  }

#if ELLE_PLATFORM_WINDOWS
  if (writer_thread)
  {
    WaitForSingleObject(writer_thread, INFINITE);
    CloseHandle(writer_thread);
    writer_thread = nullptr;
  }
#else
  if (writer_thread_valid)
  {
    pthread_join(writer_thread, nullptr);
    writer_thread_valid = false;
  }
#endif
  if (log_file)
  {
    fclose(log_file);
    log_file = nullptr;
  }
}

} // namespace elle::core
