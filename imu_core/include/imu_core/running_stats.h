// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Single-pass mean and variance with the Welford algorithm.
//
// The naive formula var = E[x^2] - E[x]^2 loses precision when the mean
// is large compared to the spread. An accelerometer at rest has a mean
// near 9.8 m/s^2 and a noise near 0.01 m/s^2, so this matters. Welford
// updates the mean and the sum of squared differences on each sample and
// stays stable.

#ifndef IMU_CORE_RUNNING_STATS_H_
#define IMU_CORE_RUNNING_STATS_H_

#include <cmath>
#include <cstdint>
#include <limits>

namespace imu_core {

class RunningStats {
 public:
  void Add(double value) {
    ++count_;
    const double delta = value - mean_;
    mean_ += delta / static_cast<double>(count_);
    m2_ += delta * (value - mean_);
    if (value < min_) min_ = value;
    if (value > max_) max_ = value;
  }

  void Reset() { *this = RunningStats(); }

  std::uint64_t count() const { return count_; }
  double mean() const { return count_ > 0 ? mean_ : 0.0; }

  // Sample variance (divides by n - 1). Returns 0 for fewer than 2 values.
  double variance() const { return count_ > 1 ? m2_ / static_cast<double>(count_ - 1) : 0.0; }

  double stddev() const { return std::sqrt(variance()); }
  double min() const { return count_ > 0 ? min_ : 0.0; }
  double max() const { return count_ > 0 ? max_ : 0.0; }

 private:
  std::uint64_t count_ = 0;
  double mean_ = 0.0;
  double m2_ = 0.0;
  double min_ = std::numeric_limits<double>::infinity();
  double max_ = -std::numeric_limits<double>::infinity();
};

}  // namespace imu_core

#endif  // IMU_CORE_RUNNING_STATS_H_
