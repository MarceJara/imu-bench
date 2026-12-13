// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Lock-free ring buffer for one producer thread and one consumer thread.
//
// The sensor thread (producer) must never wait: a lock, an allocation or
// a file write on that thread can delay the next sensor event and add
// jitter. The producer only writes the slot and publishes the new head
// with a release store. The consumer reads the head with an acquire load,
// so it sees the slot contents. The same holds in the other direction for
// the tail.
//
// Rules:
//  - Exactly one thread calls TryPush, and exactly one thread calls TryPop.
//  - Capacity must be a power of two. One slot is not used, so the buffer
//    holds Capacity - 1 items.
//  - T must be trivially copyable.

#ifndef CAPTURE_SPSC_RING_BUFFER_H_
#define CAPTURE_SPSC_RING_BUFFER_H_

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace capture {

// Size of a cache line on the ARM and x86 CPUs that this project targets.
// std::hardware_destructive_interference_size is not available in all
// NDK versions, so the value is fixed here.
inline constexpr std::size_t kCacheLineBytes = 64;

template <typename T, std::size_t Capacity>
class SpscRingBuffer {
  static_assert(Capacity >= 2, "Capacity must be at least 2");
  static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");
  static_assert(std::is_trivially_copyable<T>::value, "T must be trivially copyable");

 public:
  SpscRingBuffer() = default;
  SpscRingBuffer(const SpscRingBuffer&) = delete;
  SpscRingBuffer& operator=(const SpscRingBuffer&) = delete;

  // Producer thread only. Returns false if the buffer is full. The item is
  // then not stored, and the caller must count it as lost.
  bool TryPush(const T& item) {
    const std::size_t head = head_.load(std::memory_order_relaxed);
    const std::size_t next = (head + 1) & kMask;
    if (next == cached_tail_) {
      cached_tail_ = tail_.load(std::memory_order_acquire);
      if (next == cached_tail_) return false;
    }
    slots_[head] = item;
    head_.store(next, std::memory_order_release);
    return true;
  }

  // Consumer thread only. Returns false if the buffer is empty.
  bool TryPop(T* item) {
    const std::size_t tail = tail_.load(std::memory_order_relaxed);
    if (tail == cached_head_) {
      cached_head_ = head_.load(std::memory_order_acquire);
      if (tail == cached_head_) return false;
    }
    *item = slots_[tail];
    tail_.store((tail + 1) & kMask, std::memory_order_release);
    return true;
  }

  // Approximate number of items. Exact only when both threads are idle.
  std::size_t SizeApprox() const {
    const std::size_t head = head_.load(std::memory_order_acquire);
    const std::size_t tail = tail_.load(std::memory_order_acquire);
    return (head - tail) & kMask;
  }

  static constexpr std::size_t capacity() { return Capacity - 1; }

 private:
  static constexpr std::size_t kMask = Capacity - 1;

  // head_ and the producer cache share a line that only the producer
  // writes. tail_ and the consumer cache share another line. This keeps
  // the two threads from invalidating each other's cache line on each
  // operation (false sharing).
  alignas(kCacheLineBytes) std::atomic<std::size_t> head_{0};
  std::size_t cached_tail_ = 0;  // Producer's last view of tail_.
  alignas(kCacheLineBytes) std::atomic<std::size_t> tail_{0};
  std::size_t cached_head_ = 0;  // Consumer's last view of head_.
  alignas(kCacheLineBytes) std::array<T, Capacity> slots_{};
};

}  // namespace capture

#endif  // CAPTURE_SPSC_RING_BUFFER_H_
