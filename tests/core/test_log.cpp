#include "core/log.hpp"
#include "core/platform.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace
{

namespace fs = std::filesystem;
using namespace elle::core;

using Lines    = std::vector<std::string>;
using LogFiles = std::vector<std::pair<long, fs::path>>;

// Helper to compare the body of a line
std::string body(const std::string &line)
{
  return line.size() > 10 ? line.substr(10) : std::string();
}

LogFiles list_logs(const fs::path &folder)
{
  LogFiles        files;
  std::error_code ec;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
  {
    std::string stem = it->path().stem().string();
    size_t      us   = stem.rfind('_');
    if (it->path().extension() == ".txt" && us != std::string::npos)
    {
      files.emplace_back(strtol(stem.c_str() + us + 1, nullptr, 10), it->path());
    }
  }
  std::ranges::sort(files);
  return files;
}

// Closes the logger then returns each file's lines in index order
std::vector<Lines> read_logs(const fs::path &folder)
{
  log_close();

  std::vector<Lines> result;
  for (const auto &f : list_logs(folder))
  {
    std::ifstream in(f.second);
    Lines         lines;
    std::string   line;
    while (std::getline(in, line))
    {
      lines.push_back(line);
    }
    result.push_back(std::move(lines));
  }
  return result;
}

class LogTest : public ::testing::Test
{
protected:
  fs::path    dir;
  std::string dir_str; // Backing storage for LogConfig::dir

  // Fresh folder every test
  void SetUp() override
  {
    const auto *info = ::testing::UnitTest::GetInstance()->current_test_info();

    std::error_code ec;
    dir = fs::temp_directory_path(ec) / "elle-tests" / (std::string(info->test_suite_name()) + "." + info->name());
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    ASSERT_FALSE(ec) << ec.message();
  }

  void TearDown() override
  {
    log_close();
    std::error_code ec;
    fs::remove_all(dir, ec);
  }

  // Starts the logger in this test's folder
  void init(long max_file_size = 0)
  {
    dir_str = dir.string();

    LogConfig config;
    config.dir = dir_str.c_str();
    if (max_file_size > 0)
    {
      config.max_file_size = max_file_size;
    }
    log_init(config);
  }
};

TEST_F(LogTest, LineFormat)
{
  init();
  LOG_INFO("hello %d", 42);

  auto logs = read_logs(dir);
  ASSERT_EQ(logs.size(), 1U);
  ASSERT_EQ(logs[0].size(), 1U);

  // [HH:MM:SS] [Global/INFO]: hello 42
  const std::string &line = logs[0][0];
  ASSERT_GE(line.size(), 11U);
  EXPECT_EQ(line[0], '[');
  EXPECT_EQ(line[3], ':');
  EXPECT_EQ(line[6], ':');
  EXPECT_EQ(line[9], ']');
  EXPECT_EQ(line.substr(10), " [Global/INFO]: hello 42");
}

TEST_F(LogTest, ContextStack)
{
  init();

  log_push_context("Render");
  LOG_INFO("rendering");
  log_push_context("Pass");
  LOG_INFO("passing");
  log_pop_context();
  LOG_INFO("rendering 2");
  log_pop_context();
  LOG_INFO("global");

  auto logs = read_logs(dir);
  ASSERT_EQ(logs.size(), 1U);
  ASSERT_EQ(logs[0].size(), 4U);

  // [HH:MM:SS] [Render/INFO]: rendering
  EXPECT_EQ(body(logs[0][0]), " [Render/INFO]: rendering");
  // [HH:MM:SS] [Pass/INFO]: passing
  EXPECT_EQ(body(logs[0][1]), " [Pass/INFO]: passing");
  // [HH:MM:SS] [Render/INFO]: rendering
  EXPECT_EQ(body(logs[0][2]), " [Render/INFO]: rendering 2");
  // [HH:MM:SS] [Global/INFO]: global
  EXPECT_EQ(body(logs[0][3]), " [Global/INFO]: global");
}

TEST_F(LogTest, ExplicitContext)
{
  init();

  log_msg_context(LogLevel::Warn, "Net", "sad");

  auto logs = read_logs(dir);
  ASSERT_EQ(logs.size(), 1U);
  ASSERT_EQ(logs[0].size(), 1U);

  // [HH:MM:SS] [Net/Warn]: sad
  EXPECT_EQ(body(logs[0][0]), " [Net/WARN]: sad");
}

TEST_F(LogTest, DebugFilteredInRelease)
{
  init();

  LOG_DEBUG("debug");
  LOG_INFO("info");

  auto logs = read_logs(dir);
  ASSERT_EQ(logs.size(), 1U);

  if constexpr (LOG_MIN_LEVEL <= LogLevel::Debug)
  {
    ASSERT_EQ(logs[0].size(), 2U);
  }
  else
  {
    ASSERT_EQ(logs[0].size(), 1U);
  }
}

TEST_F(LogTest, LongMessageTruncated)
{
  init();

  LOG_INFO("%s", std::string(2000, 'a').c_str());
  LOG_INFO("after");

  auto logs = read_logs(dir);
  ASSERT_EQ(logs.size(), 1U);
  ASSERT_EQ(logs[0].size(), 2U);

  // [HH:MM:SS] [Global/Info]: aaaaaaaaaa...
  const std::string &line   = logs[0][0];
  const std::string  prefix = " [Global/INFO]: ";
  ASSERT_LT(line.size(), 2000U);
  ASSERT_GT(line.size(), 10 + prefix.size());
  EXPECT_EQ(body(line).compare(0, prefix.size(), prefix), 0);
  EXPECT_EQ(line.find_first_not_of('a', 10 + prefix.size()), std::string::npos);
  // [HH:MM:SS] [Global/Info]: after
  EXPECT_EQ(body(logs[0][1]), " [Global/INFO]: after");
}

TEST_F(LogTest, NewFilePerInit)
{
  init();

  LOG_INFO("file 1");

  log_close();
  init();

  LOG_INFO("file 2");

  auto logs = read_logs(dir);
  ASSERT_EQ(logs.size(), 2U);
  ASSERT_EQ(logs[0].size(), 1U);
  ASSERT_EQ(logs[1].size(), 1U);
}

TEST_F(LogTest, RotatesWithoutEmptyFiles)
{
  init(100);

  for (int i = 0; i < 10; i++)
  {
    LOG_INFO("%s", std::string(50, static_cast<char>('a' + i)).c_str());
  }

  auto logs = read_logs(dir);
  ASSERT_GT(logs.size(), 1U);

  size_t k = 0;
  for (const Lines &file : logs)
  {
    ASSERT_NE(file.size(), 0U);
    for (const std::string &line : file)
    {
      EXPECT_EQ(body(line), " [Global/INFO]: " + std::string(50, static_cast<char>('a' + k)));
      k++;
    }
  }
  EXPECT_EQ(k, 10U);
}

TEST_F(LogTest, SecondInitIgnored)
{
  init();

  std::string other = (dir / "other").string();
  log_init({.dir = other.c_str()});

  LOG_INFO("hello");

  auto logs = read_logs(dir);
  ASSERT_EQ(logs.size(), 1U);
  ASSERT_EQ(logs[0].size(), 1U);
  EXPECT_FALSE(fs::exists(dir / "other"));
}

TEST_F(LogTest, UncreatableDirDisablesLogging)
{
  {
    std::ofstream blocker(dir / "blocker");
    blocker << "x";
  }

  std::string bad = (dir / "blocker" / "sub").string();
  log_init({.dir = bad.c_str()});
  LOG_INFO("dropped");
  log_close();

  EXPECT_FALSE(fs::exists(dir / "blocker" / "sub"));
  EXPECT_TRUE(fs::is_regular_file(dir / "blocker"));
}

TEST_F(LogTest, DefaultDirNextToExecutable)
{
  log_init();

  const char *d   = log_get_dir();
  size_t      len = strlen(d);
  ASSERT_GT(len, 0U);
  EXPECT_EQ(d[len - 1], '/');

  fs::path logs_dir = d;
  EXPECT_TRUE(logs_dir.is_absolute());
#if ELLE_PLATFORM_WINDOWS
  EXPECT_TRUE(fs::exists(logs_dir.parent_path().parent_path() / "elle-tests.exe"));
#else
  EXPECT_TRUE(fs::exists(logs_dir.parent_path().parent_path() / "elle-tests"));
#endif

  LogFiles before = list_logs(logs_dir);

  LOG_INFO("test");
  log_close();

  LogFiles after = list_logs(logs_dir);
  ASSERT_EQ(after.size(), before.size() + 1);

  fs::path created;
  for (const auto &f : after)
  {
    bool seen = std::ranges::any_of(before, [&](const auto &b) { return b.second == f.second; });
    if (!seen)
    {
      created = f.second;
    }
  }
  ASSERT_FALSE(created.empty());

  std::error_code ec;
  EXPECT_GT(fs::file_size(created, ec), 0U);
  EXPECT_FALSE(ec) << ec.message();

  // Remove test file
  fs::remove(created, ec);
}

TEST_F(LogTest, FailedInitThenGoodInit)
{
  {
    std::ofstream blocker(dir / "blocker");
    blocker << "x";
  }

  std::string bad = (dir / "blocker" / "sub").string();
  log_init({.dir = bad.c_str()});
  LOG_INFO("dropped");
  log_close();

  init();

  LOG_INFO("kept");

  auto logs = read_logs(dir);
  ASSERT_EQ(logs.size(), 1U);
  ASSERT_EQ(logs[0].size(), 1U);
  EXPECT_EQ(body(logs[0][0]), " [Global/INFO]: kept");
}

TEST_F(LogTest, IndexResetsAcrossDirs)
{
  std::string a = (dir / "a").string();
  std::string b = (dir / "b").string();

  for (int i = 0; i < 3; i++)
  {
    log_init({.dir = a.c_str()});
    LOG_INFO("a %d", i);
    log_close();
  }

  log_init({.dir = b.c_str()});
  LOG_INFO("b");
  log_close();

  LogFiles files_a = list_logs(dir / "a");
  ASSERT_EQ(files_a.size(), 3U);
  EXPECT_EQ(files_a.back().first, 3);

  LogFiles files_b = list_logs(dir / "b");
  ASSERT_EQ(files_b.size(), 1U);
  EXPECT_EQ(files_b[0].first, 1);
}

TEST_F(LogTest, MaxSizeResets)
{
  std::string a = (dir / "a").string();
  std::string b = (dir / "b").string();

  log_init({.dir = a.c_str(), .max_file_size = 100});
  LOG_INFO("small");
  log_close();

  log_init({.dir = b.c_str()});
  for (int i = 0; i < 10; i++)
  {
    LOG_INFO("%s", std::string(50, static_cast<char>('a' + i)).c_str());
  }

  auto logs = read_logs(dir / "b");
  ASSERT_EQ(logs.size(), 1U);
  EXPECT_EQ(logs[0].size(), 10U);
}

} // namespace
