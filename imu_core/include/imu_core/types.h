// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Plain data types shared by the capture code, the analyzer and the CLI.
// These types mirror proto/imu_session.proto. They have no Android
// dependency, so they compile on any desktop platform.

#ifndef IMU_CORE_TYPES_H_
#define IMU_CORE_TYPES_H_

#include <cstdint>
#include <string>
#include <vector>

namespace imu_core {

// Version of the session schema that this code writes and reads.
// Increment it when a change to proto/imu_session.proto is not backward
// compatible.
inline constexpr std::uint32_t kSchemaVersion = 1;

// Standard gravity, in m/s^2 (CGPM 1901).
inline constexpr double kStandardGravity = 9.80665;

// Values match the SensorType enum in proto/imu_session.proto.
enum class SensorType : std::uint8_t {
  kUnspecified = 0,
  kAccelerometer = 1,
  kGyroscope = 2,
};

// Returns a short lowercase name, for example "accelerometer".
const char* SensorTypeName(SensorType type);

// Returns the SI unit of the sensor output, for example "m/s^2".
const char* SensorUnit(SensorType type);

// One sensor event.
struct ImuSample {
  SensorType sensor = SensorType::kUnspecified;
  // Event time from the sensor HAL, in nanoseconds. On Android this is
  // the CLOCK_BOOTTIME time base. Only differences between values are
  // significant.
  std::int64_t timestamp_ns = 0;
  // Accelerometer: m/s^2. Gyroscope: rad/s. Android sensor axes.
  float x = 0.0F;
  float y = 0.0F;
  float z = 0.0F;
};

// Static properties of one sensor, as the platform reports them.
struct SensorInfo {
  SensorType type = SensorType::kUnspecified;
  std::string name;
  std::string vendor;
  float resolution = 0.0F;
  float max_range = 0.0F;
  std::int32_t min_delay_us = 0;
  std::int32_t fifo_max_event_count = 0;
};

// Identity of the device that recorded a session.
struct DeviceInfo {
  std::string manufacturer;
  std::string model;
  std::string os_version;
  std::int32_t sdk_int = 0;
  std::vector<SensorInfo> sensors;
};

// One recording. The samples of all sensors are in one list, in the
// order of arrival.
struct Session {
  std::uint32_t schema_version = kSchemaVersion;
  std::string session_id;
  std::int64_t start_unix_ms = 0;
  DeviceInfo device;
  std::int32_t requested_rate_hz = 0;
  std::string notes;
  std::vector<ImuSample> samples;
};

}  // namespace imu_core

#endif  // IMU_CORE_TYPES_H_
