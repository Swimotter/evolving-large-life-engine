#include "core/mpmc_queue.hpp"

#include <atomic>
#include <chrono>
#include <gtest/gtest.h>
#include <thread>
#include <vector>

namespace
{

using elle::core::MpmcQueue;

constexpr int N = 4;

// Small enough to live on the stack
using Queue = MpmcQueue<int, N>;

TEST(MpmcQueue, FifoOrder)
{
  Queue q;
  q.init();

  ASSERT_TRUE(q.try_push(1));
  ASSERT_TRUE(q.try_push(2));
  ASSERT_TRUE(q.try_push(3));

  int v = 0;
  ASSERT_TRUE(q.try_pop(v));
  EXPECT_EQ(v, 1);
  ASSERT_TRUE(q.try_pop(v));
  EXPECT_EQ(v, 2);
  ASSERT_TRUE(q.try_pop(v));
  EXPECT_EQ(v, 3);
}

TEST(MpmcQueue, PopFromEmptyFails)
{
  Queue q;
  q.init();

  int v = 12345;
  ASSERT_FALSE(q.try_pop(v));
  EXPECT_EQ(v, 12345);
}

TEST(MpmcQueue, PushToFullFails)
{
  Queue q;
  q.init();

  for (int i = 1; i <= N; i++)
  {
    ASSERT_TRUE(q.try_push(i));
  }
  ASSERT_FALSE(q.try_push(N + 1));

  int v = 0;
  for (int i = 1; i <= N; i++)
  {
    ASSERT_TRUE(q.try_pop(v));
    EXPECT_EQ(v, i);
  }
}

TEST(MpmcQueue, PopFreesSpace)
{
  Queue q;
  q.init();

  ASSERT_TRUE(q.try_push(1));
  ASSERT_TRUE(q.try_push(2));
  ASSERT_TRUE(q.try_push(3));
  ASSERT_TRUE(q.try_push(4));

  int v = 0;
  ASSERT_TRUE(q.try_pop(v));
  EXPECT_EQ(v, 1);
  ASSERT_TRUE(q.try_push(5));
  ASSERT_TRUE(q.try_pop(v));
  EXPECT_EQ(v, 2);
  ASSERT_TRUE(q.try_pop(v));
  EXPECT_EQ(v, 3);
  ASSERT_TRUE(q.try_pop(v));
  EXPECT_EQ(v, 4);
  ASSERT_TRUE(q.try_pop(v));
  EXPECT_EQ(v, 5);
}

TEST(MpmcQueue, WrapsAround)
{
  Queue q;
  q.init();

  int v = 0;
  for (int i = 0; i < 3 * N; i++)
  {
    ASSERT_TRUE(q.try_push(i));

    ASSERT_TRUE(q.try_pop(v));
    EXPECT_EQ(v, i);
  }
}

TEST(MpmcQueue, InitResets)
{
  Queue q;
  q.init();

  ASSERT_TRUE(q.try_push(1));
  ASSERT_TRUE(q.try_push(2));

  q.init();

  int v = 0;
  ASSERT_FALSE(q.try_pop(v));

  for (int i = 1; i <= N; i++)
  {
    ASSERT_TRUE(q.try_push(i + 2));
  }
  ASSERT_FALSE(q.try_push(N + 1));

  for (int i = 1; i <= N; i++)
  {
    ASSERT_TRUE(q.try_pop(v));
    EXPECT_EQ(v, i + 2);
  }
}

TEST(MpmcQueue, ManyProducers)
{
  constexpr int PRODUCERS    = 4;
  constexpr int PER_PRODUCER = 10000;
  constexpr int ID_SHIFT     = 20; // > PRODUCERS

  // Must be static to stay off stack
  static MpmcQueue<int, 1024> q;
  q.init();

  std::atomic<bool> go{false};   // All producers start at once
  std::atomic<bool> stop{false}; // Allow producers to stop when consumer quits

  std::vector<std::thread> producers;
  for (int id = 0; id < PRODUCERS; id++)
  {
    producers.emplace_back(
        [&, id]
        {
          while (!go.load(std::memory_order_acquire))
          {
            std::this_thread::yield();
          }
          for (int i = 0; i < PER_PRODUCER; i++)
          {
            int v = (id << ID_SHIFT) | i;
            while (!q.try_push(v))
            {
              if (stop.load(std::memory_order_relaxed))
              {
                return;
              }
              std::this_thread::yield();
            }
          }
        }
    );
  }

  go.store(true, std::memory_order_release);

  int  next[PRODUCERS] = {};
  int  received        = 0;
  bool ok              = true;
  auto deadline        = std::chrono::steady_clock::now() + std::chrono::seconds(10);

  while (received < PRODUCERS * PER_PRODUCER && ok)
  {
    int v = 0;
    if (!q.try_pop(v))
    {
      // Wait for remaining producers to push, but give up after deadline
      if (std::chrono::steady_clock::now() > deadline)
      {
        ok = false;
      }
      std::this_thread::yield();
      continue;
    }

    int id = v >> ID_SHIFT;             // Producer id
    int i  = v & ((1 << ID_SHIFT) - 1); // Producer counter

    if (id < 0 || id >= PRODUCERS || i != next[id])
    {
      ok = false;
      break;
    }
    next[id]++;
    received++;
  }

  stop.store(true, std::memory_order_relaxed);
  for (auto &t : producers)
  {
    t.join();
  }

  EXPECT_TRUE(ok);
  EXPECT_EQ(received, PRODUCERS * PER_PRODUCER);

  int v = 0;
  EXPECT_FALSE(q.try_pop(v));
}

} // namespace
