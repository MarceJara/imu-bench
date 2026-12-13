// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Overlapping Allan deviation (IEEE Std 952-1997, IEEE Std 1554-2005).
//
// For a sensor at rest, the Allan deviation curve on a log-log plot
// shows the noise terms of the sensor:
//  - slope -1/2: white noise. The value at tau = 1 s is the noise density
//    (angle random walk for a gyroscope, velocity random walk for an
//    accelerometer).
//  - flat minimum: bias instability. The minimum divided by
//    sqrt(2 ln 2 / pi) ~= 0.664 is the bias instability.
//  - slope +1/2: rate random walk.

#ifndef IMU_CORE_ALLAN_H_
#define IMU_CORE_ALLAN_H_

#include <cstddef>
#include <vector>

namespace imu_core {

struct AllanPoint {
  double tau_s = 0.0;     // Cluster time, in seconds.
  double adev = 0.0;      // Allan deviation, in sensor units.
  std::size_t terms = 0;  // Number of terms in the sum (N - 2m).
};

// Computes the overlapping Allan deviation of uniformly sampled values.
//
// values: the samples of one axis, in time order.
// tau0_s: the sample interval, in seconds.
// points_per_decade: density of the cluster sizes on a log scale.
// min_terms: a cluster size is used only if the sum has at least this
//   many terms. Fewer terms give a curve with a large error.
//
// Returns an empty list if there are fewer than 3 values or tau0_s <= 0.
std::vector<AllanPoint> OverlappingAllanDeviation(const std::vector<double>& values, double tau0_s,
                                                  int points_per_decade = 10,
                                                  std::size_t min_terms = 10);

// Noise parameters that come from an Allan deviation curve.
struct AllanSummary {
  // White noise density, in units/sqrt(Hz): the value at tau = 1 s of the
  // line with slope -1/2 that fits the white noise region of the curve.
  // 0 if the curve is empty.
  double noise_density = 0.0;
  // Number of curve points with a local slope near -1/2 that the fit used.
  // If 0, no such region exists and noise_density is adev(tau) * sqrt(tau)
  // at the first point of the curve.
  int white_noise_points = 0;
  // Allan deviation at tau = 1 s, by log-log interpolation. 0 if the curve
  // does not cover tau = 1 s.
  double adev_at_1s = 0.0;
  // Minimum of the curve divided by 0.664, in sensor units.
  double bias_instability = 0.0;
  // Tau of the minimum, in seconds.
  double bias_instability_tau_s = 0.0;
  // True if the minimum is at the last point of the curve. Then the
  // capture is too short to see the real floor, and bias_instability is
  // an upper limit only.
  bool minimum_at_end = false;
};

// Reads the noise density and the bias instability from a curve.
AllanSummary SummarizeAllan(const std::vector<AllanPoint>& curve);

}  // namespace imu_core

#endif  // IMU_CORE_ALLAN_H_
