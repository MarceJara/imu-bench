// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
// Verifies: REQ-MET-003 (jitter: mean, p50, p99, lost samples).

#include "imu_core/jitter.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

namespace imu_core {
namespace {

std::vector<std::int64_t> Uniform(std::size_t n, std::int64_t period_ns) {
  std::vector<std::int64_t> ts(n);
  for (std::size_t i = 0; i < n; ++i) ts[i] = 1000 + static_cast<std::int64_t>(i) * period_ns;
  return ts;
}

TEST(PercentileTest, InterpolatesBetweenRanks) {
  EXPECT_DOUBLE_EQ(Percentile({}, 50), 0.0);
  EXPECT_DOUBLE_EQ(Percentile({4, 1, 3, 2}, 0), 1.0);
  EXPECT_DOUBLE_EQ(Percentile({4, 1, 3, 2}, 100), 4.0);
  EXPECT_DOUBLE_EQ(Percentile({4, 1, 3, 2}, 50), 2.5);
}

TEST(JitterTest, TooFewSamples) {
  EXPECT_EQ(ComputeJitter({}).interval_count, 0U);
  EXPECT_EQ(ComputeJitter({5}).sample_count, 1U);
}

TEST(JitterTest, PerfectClockHasNoJitter) {
  const JitterStats s = ComputeJitter(Uniform(1001, 2'500'000));  // 400 Hz
  EXPECT_EQ(s.interval_count, 1000U);
  EXPECT_NEAR(s.mean_dt_s, 0.0025, 1e-12);
  EXPECT_NEAR(s.stddev_dt_s, 0.0, 1e-12);
  EXPECT_NEAR(s.p50_dt_s, 0.0025, 1e-12);
  EXPECT_NEAR(s.p99_dt_s, 0.0025, 1e-12);
  EXPECT_NEAR(s.nominal_rate_hz, 400.0, 1e-6);
  EXPECT_NEAR(s.effective_rate_hz, 400.0, 1e-6);
  EXPECT_EQ(s.dropped_samples, 0U);
  EXPECT_EQ(s.non_monotonic, 0U);
}

TEST(JitterTest, CountsLostSamplesInGaps) {
  std::vector<std::int64_t> ts = Uniform(1000, 5'000'000);  // 200 Hz
  // Remove 1 sample at index 100 and 3 samples at 500..502.
  ts.erase(ts.begin() + 500, ts.begin() + 503);
  ts.erase(ts.begin() + 100);
  const JitterStats s = ComputeJitter(ts);
  EXPECT_EQ(s.dropped_samples, 4U);
  EXPECT_NEAR(s.nominal_rate_hz, 200.0, 1e-6);
  EXPECT_NEAR(s.max_dt_s, 0.020, 1e-9);
  // The effective rate is lower than nominal because of the gaps.
  EXPECT_LT(s.effective_rate_hz, s.nominal_rate_hz);
}

TEST(JitterTest, NonMonotonicIntervalsAreCountedAndExcluded) {
  const std::vector<std::int64_t> ts = {0, 10, 20, 20, 15, 30, 40};
  const JitterStats s = ComputeJitter(ts);
  EXPECT_EQ(s.non_monotonic, 2U);
  EXPECT_EQ(s.interval_count, 4U);
}

TEST(JitterTest, P99SeesRareLongIntervals) {
  std::vector<std::int64_t> ts;
  std::int64_t t = 0;
  for (int i = 0; i < 1000; ++i) {
    t += (i % 50 == 0) ? 1'300'000 : 1'000'000;  // 2 % of intervals 30 % longer.
    ts.push_back(t);
  }
  const JitterStats s = ComputeJitter(ts);
  EXPECT_NEAR(s.p50_dt_s, 0.001, 1e-12);
  EXPECT_NEAR(s.p99_dt_s, 0.0013, 1e-9);
  EXPECT_EQ(s.dropped_samples, 0U);  // 1.3 x is below the 1.5 x gap limit.
}

}  // namespace
}  // namespace imu_core
