// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Quality report of a session: per sensor and per axis.
//
// The analyzer expects a session recorded with the device at rest on a
// stable surface. With motion, the bias and the noise values are not
// meaningful.

#ifndef IMU_CORE_ANALYZER_H_
#define IMU_CORE_ANALYZER_H_

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "imu_core/allan.h"
#include "imu_core/jitter.h"
#include "imu_core/outliers.h"
#include "imu_core/types.h"

namespace imu_core {

struct AnalyzerOptions {
  // A sample farther than this many standard deviations from the mean is
  // an outlier.
  double outlier_sigma = 5.0;
  // The Allan deviation is the slowest step. Set to false to skip it.
  bool compute_allan = true;
  int allan_points_per_decade = 10;
  // Reference for the accelerometer bias.
  double gravity = kStandardGravity;
  // An interval longer than gap_factor times the median is a gap.
  double gap_factor = 1.5;
};

struct AxisReport {
  double mean = 0.0;
  double stddev = 0.0;
  double min = 0.0;
  double max = 0.0;
  OutlierStats outliers;
  std::vector<AllanPoint> allan;
  AllanSummary allan_summary;
};

struct SensorReport {
  SensorType sensor = SensorType::kUnspecified;
  std::size_t sample_count = 0;
  double duration_s = 0.0;
  JitterStats jitter;
  std::array<AxisReport, 3> axes;  // x, y, z

  // Norm of the mean vector. For an accelerometer at rest this is the
  // measured gravity.
  double mean_norm = 0.0;
  // Accelerometer only: mean_norm - gravity, in m/s^2. This is the bias
  // along the gravity direction. It does not need the orientation of the
  // device. For a gyroscope the bias is the axis mean, so this is 0.
  double gravity_error = 0.0;
};

struct SessionReport {
  std::vector<SensorReport> sensors;
  // Problems found in the data, in plain words. Empty if there are none.
  std::vector<std::string> warnings;
};

// Analyzes all sensors in the session. Samples of a sensor type that
// is kUnspecified are ignored.
SessionReport AnalyzeSession(const Session& session, const AnalyzerOptions& options = {});

// Analyzes one stream of samples of one sensor, in arrival order.
SensorReport AnalyzeSensor(SensorType sensor, const std::vector<ImuSample>& samples,
                           const AnalyzerOptions& options = {});

}  // namespace imu_core

#endif  // IMU_CORE_ANALYZER_H_
