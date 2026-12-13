// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

#include "imu_core/outliers.h"

#include <cmath>

namespace imu_core {

OutlierStats FindOutliers(const std::vector<double>& values, double mean, double stddev,
                          double threshold_sigma) {
  OutlierStats stats;
  stats.threshold_sigma = threshold_sigma;
  if (!(stddev > 0.0)) return stats;

  const double limit = threshold_sigma * stddev;
  for (std::size_t i = 0; i < values.size(); ++i) {
    if (std::fabs(values[i] - mean) > limit) {
      ++stats.count;
      if (stats.first_indices.size() < OutlierStats::kMaxListed) {
        stats.first_indices.push_back(i);
      }
    }
  }
  return stats;
}

}  // namespace imu_core
