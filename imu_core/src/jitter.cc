// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

#include "imu_core/jitter.h"

#include <algorithm>
#include <cmath>

#include "imu_core/running_stats.h"

namespace imu_core {
namespace {

constexpr double kNsToS = 1e-9;

// Percentile of values that are already in ascending order.
double SortedPercentile(const std::vector<double>& sorted, double p) {
  if (sorted.empty()) return 0.0;
  const double clamped = std::min(100.0, std::max(0.0, p));
  const double rank = clamped / 100.0 * static_cast<double>(sorted.size() - 1);
  const auto lo = static_cast<std::size_t>(std::floor(rank));
  const auto hi = static_cast<std::size_t>(std::ceil(rank));
  const double fraction = rank - static_cast<double>(lo);
  return sorted[lo] + fraction * (sorted[hi] - sorted[lo]);
}

}  // namespace

double Percentile(std::vector<double> values, double p) {
  std::sort(values.begin(), values.end());
  return SortedPercentile(values, p);
}

JitterStats ComputeJitter(const std::vector<std::int64_t>& timestamps_ns, double gap_factor) {
  JitterStats stats;
  stats.sample_count = timestamps_ns.size();
  if (timestamps_ns.size() < 2) return stats;

  std::vector<double> intervals_s;
  intervals_s.reserve(timestamps_ns.size() - 1);
  RunningStats running;
  for (std::size_t i = 1; i < timestamps_ns.size(); ++i) {
    const std::int64_t dt_ns = timestamps_ns[i] - timestamps_ns[i - 1];
    if (dt_ns <= 0) {
      ++stats.non_monotonic;
      continue;
    }
    const double dt_s = static_cast<double>(dt_ns) * kNsToS;
    intervals_s.push_back(dt_s);
    running.Add(dt_s);
  }
  if (intervals_s.empty()) return stats;

  stats.interval_count = intervals_s.size();
  stats.mean_dt_s = running.mean();
  stats.stddev_dt_s = running.stddev();
  stats.min_dt_s = running.min();
  stats.max_dt_s = running.max();

  // The gap count below needs the median, so sort a copy first.
  std::vector<double> sorted = intervals_s;
  std::sort(sorted.begin(), sorted.end());
  stats.p50_dt_s = SortedPercentile(sorted, 50.0);
  stats.p99_dt_s = SortedPercentile(sorted, 99.0);
  stats.nominal_rate_hz = 1.0 / stats.p50_dt_s;

  const double span_s = static_cast<double>(timestamps_ns.back() - timestamps_ns.front()) * kNsToS;
  if (span_s > 0.0) {
    stats.effective_rate_hz = static_cast<double>(timestamps_ns.size() - 1) / span_s;
  }

  const double gap_threshold_s = gap_factor * stats.p50_dt_s;
  for (const double dt_s : intervals_s) {
    if (dt_s > gap_threshold_s) {
      const auto slots = std::llround(dt_s / stats.p50_dt_s);
      if (slots > 1) stats.dropped_samples += static_cast<std::uint64_t>(slots - 1);
    }
  }
  return stats;
}

}  // namespace imu_core
