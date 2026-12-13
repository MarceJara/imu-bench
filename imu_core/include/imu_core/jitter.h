// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Timing quality of one sensor stream: sample interval statistics and an
// estimate of lost samples.

#ifndef IMU_CORE_JITTER_H_
#define IMU_CORE_JITTER_H_

#include <cstddef>
#include <cstdint>
#include <vector>

namespace imu_core {

struct JitterStats {
  // Number of timestamps in the stream.
  std::size_t sample_count = 0;
  // Number of intervals used for the statistics (positive intervals only).
  std::size_t interval_count = 0;

  // Interval statistics, in seconds.
  double mean_dt_s = 0.0;
  double stddev_dt_s = 0.0;
  double p50_dt_s = 0.0;
  double p99_dt_s = 0.0;
  double min_dt_s = 0.0;
  double max_dt_s = 0.0;

  // 1 / p50 interval. The median is robust to gaps, so it gives the rate
  // that the sensor tries to keep.
  double nominal_rate_hz = 0.0;
  // (sample_count - 1) / (last - first timestamp).
  double effective_rate_hz = 0.0;

  // Estimate of missing samples. An interval longer than
  // gap_factor * p50 counts as round(dt / p50) - 1 lost samples.
  std::uint64_t dropped_samples = 0;
  // Number of intervals that are zero or negative (timestamp did not
  // increase). These intervals are not in the statistics above.
  std::uint64_t non_monotonic = 0;
};

// Computes the timing statistics of a timestamp list, in nanoseconds,
// in arrival order. An interval longer than gap_factor times the median
// interval counts as a gap.
JitterStats ComputeJitter(const std::vector<std::int64_t>& timestamps_ns, double gap_factor = 1.5);

// Returns the p-th percentile (0..100) of the values with linear
// interpolation between the closest ranks. Returns 0 for an empty list.
// The function sorts a copy of the input.
double Percentile(std::vector<double> values, double p);

}  // namespace imu_core

#endif  // IMU_CORE_JITTER_H_
