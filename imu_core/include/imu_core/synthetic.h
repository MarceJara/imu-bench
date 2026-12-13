// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Generator of synthetic IMU sessions with known noise parameters. The
// tests use it to check the analyzer against true values. The CLI uses it
// to make demo files without a phone.

#ifndef IMU_CORE_SYNTHETIC_H_
#define IMU_CORE_SYNTHETIC_H_

#include <array>
#include <cstdint>

#include "imu_core/types.h"

namespace imu_core {

// Noise model of one axis: constant bias + white noise + bias random walk.
struct AxisNoiseModel {
  // Constant offset, in sensor units.
  double bias = 0.0;
  // White noise density, in units/sqrt(Hz). The standard deviation of one
  // sample is noise_density * sqrt(rate_hz).
  double noise_density = 0.0;
  // Rate random walk, in units/s/sqrt(Hz). Each sample adds a step with a
  // standard deviation of random_walk * sqrt(dt).
  double random_walk = 0.0;
};

struct SyntheticConfig {
  double rate_hz = 200.0;
  double duration_s = 60.0;
  std::uint64_t seed = 1;

  // True signal at rest. The default puts gravity on +z, as for a phone
  // that lies flat with the screen up.
  std::array<double, 3> accel_truth = {0.0, 0.0, kStandardGravity};
  std::array<AxisNoiseModel, 3> accel = {};
  std::array<AxisNoiseModel, 3> gyro = {};

  // Standard deviation of the timestamp error, in nanoseconds.
  double timestamp_jitter_ns = 0.0;
  // Probability that a sample is lost (0..1).
  double drop_probability = 0.0;
  // Number of spikes of 20 sigma added to accelerometer x at random
  // indices.
  int accel_spikes = 0;

  bool with_accel = true;
  bool with_gyro = true;
};

// Returns a config with noise values typical of a phone-grade MEMS IMU.
SyntheticConfig TypicalPhoneConfig();

// Generates a session. The output is deterministic for a given config and
// standard library.
Session GenerateSyntheticSession(const SyntheticConfig& config);

}  // namespace imu_core

#endif  // IMU_CORE_SYNTHETIC_H_
