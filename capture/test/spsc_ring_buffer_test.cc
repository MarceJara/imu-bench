// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
// Verifies: REQ-CAP-003 (lock-free hand-off between the sensor thread and
// the writer thread, no reorder, no loss when there is space).

#include "capture/spsc_ring_buffer.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <thread>

namespace capture {
namespace {

TEST(SpscRingBufferTest, EmptyAndFull) {
  using Ring = SpscRingBuffer<int, 4>;
  Ring ring;
  int value = 0;
  EXPECT_FALSE(ring.TryPop(&value));
  EXPECT_EQ(Ring::capacity(), 3U);
  EXPECT_TRUE(ring.TryPush(1));
  EXPECT_TRUE(ring.TryPush(2));
  EXPECT_TRUE(ring.TryPush(3));
  EXPECT_FALSE(ring.TryPush(4));  // Full: capacity is 3.
  EXPECT_EQ(ring.SizeApprox(), 3U);
  ASSERT_TRUE(ring.TryPop(&value));
  EXPECT_EQ(value, 1);
  EXPECT_TRUE(ring.TryPush(4));
  for (int expected : {2, 3, 4}) {
    ASSERT_TRUE(ring.TryPop(&value));
    EXPECT_EQ(value, expected);
  }
  EXPECT_FALSE(ring.TryPop(&value));
  EXPECT_EQ(ring.SizeApprox(), 0U);
}

TEST(SpscRingBufferTest, WrapsAroundManyTimes) {
  SpscRingBuffer<std::uint32_t, 8> ring;
  std::uint32_t next_in = 0;
  std::uint32_t next_out = 0;
  for (int round = 0; round < 1000; ++round) {
    while (ring.TryPush(next_in)) ++next_in;
    std::uint32_t v = 0;
    for (int k = 0; k < 3 && ring.TryPop(&v); ++k) {
      ASSERT_EQ(v, next_out);
      ++next_out;
    }
  }
}

// Two threads, many items: the consumer must see every item once, in
// order. Run this test with ThreadSanitizer to check the memory order.
TEST(SpscRingBufferTest, TwoThreadsKeepOrderAndLoseNothing) {
  static constexpr std::uint64_t kItems = 2'000'000;
  auto ring = std::make_unique<SpscRingBuffer<std::uint64_t, 1024>>();

  std::thread producer([&ring] {
    for (std::uint64_t i = 0; i < kItems;) {
      if (ring->TryPush(i)) {
        ++i;
      } else {
        std::this_thread::yield();
      }
    }
  });

  std::uint64_t expected = 0;
  std::uint64_t value = 0;
  while (expected < kItems) {
    if (ring->TryPop(&value)) {
      ASSERT_EQ(value, expected);
      ++expected;
    } else {
      std::this_thread::yield();
    }
  }
  producer.join();
  EXPECT_FALSE(ring->TryPop(&value));
}

}  // namespace
}  // namespace capture
