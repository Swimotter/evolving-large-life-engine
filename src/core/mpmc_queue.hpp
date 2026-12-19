#pragma once

#include <atomic>
#include <stddef.h>
#include <stdint.h>

namespace elle::core
{

template <typename T, size_t N> struct MpmcQueue
{
  static_assert((N & (N - 1)) == 0, "N must be a power of two");

  struct Slot
  {
    std::atomic<size_t> sequence;
    T                   value = {};
  };

  void init()
  {
    for (size_t i = 0; i < N; i++)
    {
      slots[i].sequence.store(i, std::memory_order_relaxed);
    }
    enqueue_pos.store(0, std::memory_order_relaxed);
    dequeue_pos.store(0, std::memory_order_relaxed);
  }

  bool try_push(const T &v)
  {
    size_t pos  = enqueue_pos.load(std::memory_order_relaxed);
    Slot  *slot = nullptr;
    while (true)
    {
      slot          = &slots[pos & (N - 1)];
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

    slot->value = v;
    slot->sequence.store(pos + 1, std::memory_order_release);

    return true;
  }

  bool try_pop(T &out)
  {
    size_t pos  = dequeue_pos.load(std::memory_order_relaxed);
    Slot  *slot = nullptr;

    while (true)
    {
      slot          = &slots[pos & (N - 1)];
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

    out = slot->value;
    slot->sequence.store(pos + N, std::memory_order_release);

    return true;
  }

  Slot                slots[N];
  std::atomic<size_t> enqueue_pos{0};
  std::atomic<size_t> dequeue_pos{0};
};

} // namespace elle::core
