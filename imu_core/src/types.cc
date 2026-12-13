// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

#include "imu_core/types.h"

namespace imu_core {

const char* SensorTypeName(SensorType type) {
  switch (type) {
    case SensorType::kAccelerometer:
      return "accelerometer";
    case SensorType::kGyroscope:
      return "gyroscope";
    case SensorType::kUnspecified:
      break;
  }
  return "unspecified";
}

const char* SensorUnit(SensorType type) {
  switch (type) {
    case SensorType::kAccelerometer:
      return "m/s^2";
    case SensorType::kGyroscope:
      return "rad/s";
    case SensorType::kUnspecified:
      break;
  }
  return "?";
}

}  // namespace imu_core
