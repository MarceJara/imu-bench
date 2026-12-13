// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
// Verifies: REQ-MET-002 (noise with Welford).

#include "imu_core/running_stats.h"

#include <gtest/gtest.h>

#include <random>
#include <vector>

namespace imu_core {
namespace {

TEST(RunningStatsTest, EmptyGivesZeros) {
  RunningStats s;
  EXPECT_EQ(s.count(), 0U);
  EXPECT_EQ(s.mean(), 0.0);
  EXPECT_EQ(s.variance(), 0.0);
  EXPECT_EQ(s.min(), 0.0);
  EXPECT_EQ(s.max(), 0.0);
}

TEST(RunningStatsTest, SingleValueHasZeroVariance) {
  RunningStats s;
  s.Add(3.5);
  EXPECT_EQ(s.mean(), 3.5);
  EXPECT_EQ(s.variance(), 0.0);
}

TEST(RunningStatsTest, MatchesTwoPassFormula) {
  const std::vector<double> values = {2, 4, 4, 4, 5, 5, 7, 9};
  RunningStats s;
  for (double v : values) s.Add(v);
  EXPECT_DOUBLE_EQ(s.mean(), 5.0);
  // Sample variance: sum((x - 5)^2) / 7 = 32 / 7.
  EXPECT_DOUBLE_EQ(s.variance(), 32.0 / 7.0);
  EXPECT_EQ(s.min(), 2.0);
  EXPECT_EQ(s.max(), 9.0);
}

// The naive E[x^2] - E[x]^2 formula fails here. Welford must not.
TEST(RunningStatsTest, StableWithLargeOffset) {
  RunningStats s;
  const double offset = 1e9;
  for (int i = 0; i < 1000; ++i) s.Add(offset + (i % 2 == 0 ? 0.001 : -0.001));
  EXPECT_NEAR(s.mean(), offset, 1e-6);
  EXPECT_NEAR(s.stddev(), 0.001, 1e-6);
}

TEST(RunningStatsTest, GaussianNoiseEstimate) {
  std::mt19937_64 rng(7);
  std::normal_distribution<double> dist(9.81, 0.02);
  RunningStats s;
  for (int i = 0; i < 200000; ++i) s.Add(dist(rng));
  EXPECT_NEAR(s.mean(), 9.81, 1e-3);
  EXPECT_NEAR(s.stddev(), 0.02, 2e-4);
}

}  // namespace
}  // namespace imu_core
