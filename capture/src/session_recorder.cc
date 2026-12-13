// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

#include "capture/session_recorder.h"

#include <chrono>

namespace capture {
namespace {

// The writer sleeps this long when the buffer is empty. At 800 events/s
// this is about 2 events per wake-up, and the cost is low.
constexpr std::chrono::milliseconds kIdleSleep(2);
// The writer publishes a new snapshot after this many samples.
constexpr int kSnapshotEvery = 256;

std::int64_t SteadyNowNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

LiveSensorStats ToLive(const std::array<imu_core::RunningStats, 3>& axes, std::int64_t first_ns,
                       std::int64_t last_ns) {
  LiveSensorStats live;
  live.count = axes[0].count();
  for (std::size_t i = 0; i < 3; ++i) {
    live.mean[i] = axes[i].mean();
    live.stddev[i] = axes[i].stddev();
  }
  if (live.count > 1 && last_ns > first_ns) {
    live.rate_hz =
        static_cast<double>(live.count - 1) / (static_cast<double>(last_ns - first_ns) * 1e-9);
  }
  return live;
}

}  // namespace

SessionRecorder::~SessionRecorder() { Stop(); }

bool SessionRecorder::Start(const std::string& path, const imu_core::Session& header,
                            std::string* error) {
  if (running_.load(std::memory_order_acquire)) {
    *error = "the recorder is already running";
    return false;
  }
  if (!writer_.Open(path, header, error)) return false;

  accel_ = SensorAccumulator();
  gyro_ = SensorAccumulator();
  write_failed_ = false;
  overflow_.store(0, std::memory_order_relaxed);
  stop_requested_.store(false, std::memory_order_relaxed);
  start_steady_ns_ = SteadyNowNs();
  {
    std::lock_guard<std::mutex> lock(snapshot_mutex_);
    snapshot_ = LiveSnapshot();
    snapshot_.running = true;
  }
  // Drain any item left from a previous run.
  imu_core::ImuSample discard;
  while (ring_.TryPop(&discard)) {
  }

  running_.store(true, std::memory_order_release);
  writer_thread_ = std::thread(&SessionRecorder::WriterLoop, this);
  return true;
}

bool SessionRecorder::Push(const imu_core::ImuSample& sample) {
  if (!running_.load(std::memory_order_acquire) ||
      stop_requested_.load(std::memory_order_relaxed)) {
    return false;
  }
  if (!ring_.TryPush(sample)) {
    overflow_.fetch_add(1, std::memory_order_relaxed);
    return false;
  }
  return true;
}

bool SessionRecorder::Stop() {
  if (!writer_thread_.joinable()) return !write_failed_;
  stop_requested_.store(true, std::memory_order_release);
  writer_thread_.join();
  running_.store(false, std::memory_order_release);
  if (!writer_.Close()) write_failed_ = true;
  PublishSnapshot();
  std::lock_guard<std::mutex> lock(snapshot_mutex_);
  snapshot_.running = false;
  return !write_failed_;
}

void SessionRecorder::WriterLoop() {
  imu_core::ImuSample sample;
  int since_snapshot = 0;
  for (;;) {
    // Read the flag before the drain. If stop was requested, the producer
    // no longer pushes, so this drain gets every sample.
    const bool stopping = stop_requested_.load(std::memory_order_acquire);
    bool any = false;
    while (ring_.TryPop(&sample)) {
      any = true;
      Consume(sample);
      if (++since_snapshot >= kSnapshotEvery) {
        PublishSnapshot();
        since_snapshot = 0;
      }
    }
    if (stopping) break;
    if (!any) {
      PublishSnapshot();
      std::this_thread::sleep_for(kIdleSleep);
    }
  }
}

void SessionRecorder::Consume(const imu_core::ImuSample& sample) {
  if (!writer_.Append(sample)) write_failed_ = true;
  SensorAccumulator* acc = nullptr;
  if (sample.sensor == imu_core::SensorType::kAccelerometer) {
    acc = &accel_;
  } else if (sample.sensor == imu_core::SensorType::kGyroscope) {
    acc = &gyro_;
  }
  if (acc == nullptr) return;
  if (acc->axes[0].count() == 0) acc->first_ns = sample.timestamp_ns;
  acc->last_ns = sample.timestamp_ns;
  acc->axes[0].Add(sample.x);
  acc->axes[1].Add(sample.y);
  acc->axes[2].Add(sample.z);
}

void SessionRecorder::PublishSnapshot() {
  LiveSnapshot next;
  next.running = true;
  next.elapsed_s = static_cast<double>(SteadyNowNs() - start_steady_ns_) * 1e-9;
  next.accel = ToLive(accel_.axes, accel_.first_ns, accel_.last_ns);
  next.gyro = ToLive(gyro_.axes, gyro_.first_ns, gyro_.last_ns);
  next.overflow = overflow_.load(std::memory_order_relaxed);
  next.bytes_written = writer_.bytes_written();
  next.write_failed = write_failed_;
  std::lock_guard<std::mutex> lock(snapshot_mutex_);
  snapshot_ = next;
}

LiveSnapshot SessionRecorder::Snapshot() const {
  std::lock_guard<std::mutex> lock(snapshot_mutex_);
  return snapshot_;
}

}  // namespace capture
