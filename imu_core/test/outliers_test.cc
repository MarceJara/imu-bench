// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
// Verifies: REQ-MET-005 (outliers above 5 sigma are reported).

#include "imu_core/outliers.h"

#include <gtest/gtest.h>

#include <vector>

namespace imu_core {
namespace {

TEST(OutliersTest, ZeroStddevHasNoOutliers) {
  const OutlierStats s = FindOutliers({1, 1, 1}, 1.0, 0.0);
  EXPECT_EQ(s.count, 0U);
}

TEST(OutliersTest, FindsValuesBeyondThreshold) {
  std::vector<double> v(100, 0.0);
  v[10] = 6.0;
  v[50] = -5.5;
  v[70] = 4.9;  // Below 5 sigma: not an outlier.
  const OutlierStats s = FindOutliers(v, 0.0, 1.0, 5.0);
  EXPECT_EQ(s.count, 2U);
  ASSERT_EQ(s.first_indices.size(), 2U);
  EXPECT_EQ(s.first_indices[0], 10U);
  EXPECT_EQ(s.first_indices[1], 50U);
  EXPECT_EQ(s.threshold_sigma, 5.0);
}

TEST(OutliersTest, ListIsLimited) {
  std::vector<double> v(100, 100.0);
  const OutlierStats s = FindOutliers(v, 0.0, 1.0);
  EXPECT_EQ(s.count, 100U);
  EXPECT_EQ(s.first_indices.size(), OutlierStats::kMaxListed);
}

}  // namespace
}  // namespace imu_core
