// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Reads the accelerometer and the gyroscope with the NDK sensor API
// (ASensorManager, ASensorEventQueue, ALooper) on a dedicated thread.
//
// Why native and not the Java SensorManager: events reach the callback
// without a JNI crossing and without garbage collection pauses, so the
// timestamps and the delivery are as close as possible to the HAL.
//
// Android only. The class is not compiled on other platforms.

#ifndef CAPTURE_ANDROID_IMU_SOURCE_H_
#define CAPTURE_ANDROID_IMU_SOURCE_H_

#if defined(__ANDROID__)

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "imu_core/types.h"

namespace capture {

class AndroidImuSource {
 public:
  // Called on the sensor thread for each event. Must not block.
  using Callback = std::function<void(const imu_core::ImuSample&)>;

  struct Options {
    // Package name of the app. Android uses it to apply the
    // HIGH_SAMPLING_RATE_SENSORS permission of the app.
    std::string package_name;
    // Requested rate in Hz. 0 requests the fastest rate of each sensor
    // (its minimum delay).
    std::int32_t rate_hz = 200;
    bool accelerometer = true;
    bool gyroscope = true;
  };

  AndroidImuSource() = default;
  ~AndroidImuSource();

  AndroidImuSource(const AndroidImuSource&) = delete;
  AndroidImuSource& operator=(const AndroidImuSource&) = delete;

  // Returns the properties of the default accelerometer and gyroscope.
  // A sensor that the device does not have is not in the list.
  static std::vector<imu_core::SensorInfo> QuerySensors(const std::string& package_name);

  // Starts the sensor thread. Returns false and sets error if no
  // requested sensor exists or the event queue cannot be created.
  bool Start(const Options& options, Callback callback, std::string* error);

  // Stops the sensor thread and disables the sensors. Safe to call twice.
  void Stop();

  // Number of events that the HAL reported with a sensor type that was
  // not requested. Normally 0.
  std::uint64_t unexpected_events() const { return unexpected_events_.load(); }

 private:
  void Run(Options options, std::string* start_error, std::atomic<int>* start_state);

  Callback callback_;
  std::thread thread_;
  std::atomic<bool> running_{false};
  std::atomic<void*> looper_{nullptr};  // ALooper* of the sensor thread.
  std::atomic<std::uint64_t> unexpected_events_{0};
};

}  // namespace capture

#endif  // defined(__ANDROID__)

#endif  // CAPTURE_ANDROID_IMU_SOURCE_H_
