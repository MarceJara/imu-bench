// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Detection of samples that are far from the mean. The analyzer reports
// them. It does not remove them, because a spike can be a real event
// (for example, a knock on the table) or a sensor fault.

#ifndef IMU_CORE_OUTLIERS_H_
#define IMU_CORE_OUTLIERS_H_

#include <cstddef>
#include <vector>

namespace imu_core {

struct OutlierStats {
  double threshold_sigma = 0.0;
  std::size_t count = 0;
  // Indices of the first outliers, at most kMaxListed.
  std::vector<std::size_t> first_indices;

  static constexpr std::size_t kMaxListed = 10;
};

// Finds the values with |value - mean| > threshold_sigma * stddev.
// If stddev is 0, no value is an outlier.
OutlierStats FindOutliers(const std::vector<double>& values, double mean, double stddev,
                          double threshold_sigma = 5.0);

}  // namespace imu_core

#endif  // IMU_CORE_OUTLIERS_H_
