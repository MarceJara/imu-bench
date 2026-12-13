// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

#if defined(__ANDROID__)

#include "capture/android_imu_source.h"

#include <android/log.h>
#include <android/looper.h>
#include <android/sensor.h>

#include <chrono>
#include <thread>

namespace capture {
namespace {

constexpr const char* kLogTag = "imu-bench";
constexpr int kLooperId = 1;
constexpr int kPollTimeoutMs = 100;
constexpr int kEventBatch = 64;

struct Requested {
  int android_type;
  imu_core::SensorType type;
};

constexpr Requested kSensors[] = {
    {ASENSOR_TYPE_ACCELEROMETER, imu_core::SensorType::kAccelerometer},
    {ASENSOR_TYPE_GYROSCOPE, imu_core::SensorType::kGyroscope},
};

imu_core::SensorInfo Describe(const ASensor* sensor, imu_core::SensorType type) {
  imu_core::SensorInfo info;
  info.type = type;
  const char* name = ASensor_getName(sensor);
  const char* vendor = ASensor_getVendor(sensor);
  info.name = name != nullptr ? name : "";
  info.vendor = vendor != nullptr ? vendor : "";
  info.resolution = ASensor_getResolution(sensor);
  info.min_delay_us = ASensor_getMinDelay(sensor);
  info.fifo_max_event_count = ASensor_getFifoMaxEventCount(sensor);
  // The NDK has no getter for the maximum range. The app fills it from the
  // Java Sensor API.
  return info;
}

}  // namespace

AndroidImuSource::~AndroidImuSource() { Stop(); }

std::vector<imu_core::SensorInfo> AndroidImuSource::QuerySensors(const std::string& package_name) {
  std::vector<imu_core::SensorInfo> result;
  ASensorManager* manager = ASensorManager_getInstanceForPackage(package_name.c_str());
  if (manager == nullptr) return result;
  for (const Requested& r : kSensors) {
    const ASensor* sensor = ASensorManager_getDefaultSensor(manager, r.android_type);
    if (sensor != nullptr) result.push_back(Describe(sensor, r.type));
  }
  return result;
}

bool AndroidImuSource::Start(const Options& options, Callback callback, std::string* error) {
  if (thread_.joinable()) {
    *error = "the sensor source is already running";
    return false;
  }
  callback_ = std::move(callback);
  unexpected_events_.store(0);
  running_.store(true);

  std::string start_error;
  std::atomic<int> start_state{0};  // 0: pending, 1: ok, -1: failed.
  thread_ = std::thread(&AndroidImuSource::Run, this, options, &start_error, &start_state);
  while (start_state.load(std::memory_order_acquire) == 0) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  if (start_state.load() < 0) {
    thread_.join();
    running_.store(false);
    if (auto* looper = static_cast<ALooper*>(looper_.exchange(nullptr))) {
      ALooper_release(looper);
    }
    *error = start_error;
    return false;
  }
  return true;
}

void AndroidImuSource::Stop() {
  if (!thread_.joinable()) return;
  running_.store(false, std::memory_order_release);
  auto* looper = static_cast<ALooper*>(looper_.load());
  if (looper != nullptr) ALooper_wake(looper);
  thread_.join();
  if (looper != nullptr) ALooper_release(looper);
  looper_.store(nullptr);
}

void AndroidImuSource::Run(Options options, std::string* start_error,
                           std::atomic<int>* start_state) {
  auto fail = [&](const std::string& message) {
    *start_error = message;
    start_state->store(-1, std::memory_order_release);
  };

  ASensorManager* manager = ASensorManager_getInstanceForPackage(options.package_name.c_str());
  if (manager == nullptr) return fail("ASensorManager is not available");

  ALooper* looper = ALooper_prepare(ALOOPER_PREPARE_ALLOW_NON_CALLBACKS);
  if (looper == nullptr) return fail("ALooper_prepare failed");
  ALooper_acquire(looper);  // Released by Stop() after the join.
  looper_.store(looper);

  ASensorEventQueue* queue =
      ASensorManager_createEventQueue(manager, looper, kLooperId, nullptr, nullptr);
  if (queue == nullptr) return fail("ASensorManager_createEventQueue failed");

  std::vector<const ASensor*> enabled;
  for (const Requested& r : kSensors) {
    const bool wanted = (r.type == imu_core::SensorType::kAccelerometer && options.accelerometer) ||
                        (r.type == imu_core::SensorType::kGyroscope && options.gyroscope);
    if (!wanted) continue;
    const ASensor* sensor = ASensorManager_getDefaultSensor(manager, r.android_type);
    if (sensor == nullptr) {
      __android_log_print(ANDROID_LOG_WARN, kLogTag, "no default sensor of type %d",
                          r.android_type);
      continue;
    }
    const int min_delay_us = ASensor_getMinDelay(sensor);
    const int period_us = options.rate_hz > 0 ? 1000000 / options.rate_hz : min_delay_us;
    // maxBatchReportLatencyUs = 0: deliver each event at once, no FIFO
    // batching, so the delivery jitter is the real one.
    if (ASensorEventQueue_registerSensor(queue, sensor, period_us, 0) < 0) {
      __android_log_print(ANDROID_LOG_WARN, kLogTag, "cannot register sensor type %d",
                          r.android_type);
      continue;
    }
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "%s: period %d us (min delay %d us)",
                        ASensor_getName(sensor), period_us, min_delay_us);
    enabled.push_back(sensor);
  }
  if (enabled.empty()) {
    ASensorManager_destroyEventQueue(manager, queue);
    return fail("no requested sensor is available on this device");
  }
  start_state->store(1, std::memory_order_release);

  ASensorEvent events[kEventBatch];
  while (running_.load(std::memory_order_acquire)) {
    const int id = ALooper_pollOnce(kPollTimeoutMs, nullptr, nullptr, nullptr);
    if (id == ALOOPER_POLL_ERROR) {
      __android_log_print(ANDROID_LOG_ERROR, kLogTag, "ALooper_pollOnce error");
      break;
    }
    if (id != kLooperId) continue;  // Timeout or wake.
    ssize_t count = 0;
    while ((count = ASensorEventQueue_getEvents(queue, events, kEventBatch)) > 0) {
      for (ssize_t i = 0; i < count; ++i) {
        const ASensorEvent& e = events[i];
        imu_core::ImuSample sample;
        if (e.type == ASENSOR_TYPE_ACCELEROMETER) {
          sample.sensor = imu_core::SensorType::kAccelerometer;
        } else if (e.type == ASENSOR_TYPE_GYROSCOPE) {
          sample.sensor = imu_core::SensorType::kGyroscope;
        } else {
          unexpected_events_.fetch_add(1, std::memory_order_relaxed);
          continue;
        }
        sample.timestamp_ns = e.timestamp;
        sample.x = e.data[0];
        sample.y = e.data[1];
        sample.z = e.data[2];
        callback_(sample);
      }
    }
  }

  for (const ASensor* sensor : enabled) ASensorEventQueue_disableSensor(queue, sensor);
  ASensorManager_destroyEventQueue(manager, queue);
}

}  // namespace capture

#endif  // defined(__ANDROID__)
