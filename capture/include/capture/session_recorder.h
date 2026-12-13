// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Moves samples from the sensor thread to a session file.
//
//   sensor thread --Push()--> SpscRingBuffer --writer thread--> .imupb file
//                                                         \--> live stats
//
// Push() is lock-free and does not allocate, so it is safe on the sensor
// thread. The writer thread does the file I/O and the statistics. This
// class has no Android dependency, so the host tests can run it.

#ifndef CAPTURE_SESSION_RECORDER_H_
#define CAPTURE_SESSION_RECORDER_H_

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

#include "capture/spsc_ring_buffer.h"
#include "imu_core/running_stats.h"
#include "imu_core/session_file.h"
#include "imu_core/types.h"

namespace capture {

// Statistics of one sensor while the capture runs.
struct LiveSensorStats {
  std::uint64_t count = 0;
  double rate_hz = 0.0;  // From the first and last timestamp.
  std::array<double, 3> mean = {0.0, 0.0, 0.0};
  std::array<double, 3> stddev = {0.0, 0.0, 0.0};
};

struct LiveSnapshot {
  bool running = false;
  double elapsed_s = 0.0;
  LiveSensorStats accel;
  LiveSensorStats gyro;
  // Samples that did not fit in the ring buffer (writer too slow).
  std::uint64_t overflow = 0;
  std::uint64_t bytes_written = 0;
  bool write_failed = false;
};

// The ring buffer is a member (about 2 MiB). Create the recorder on the
// heap, for example with std::make_unique, not on a thread stack.
class SessionRecorder {
 public:
  // 2^16 slots: about 80 s of data at 800 events/s. The writer drains
  // the buffer every few milliseconds, so the margin is large.
  static constexpr std::size_t kRingCapacity = 1U << 16;

  SessionRecorder() = default;
  ~SessionRecorder();

  SessionRecorder(const SessionRecorder&) = delete;
  SessionRecorder& operator=(const SessionRecorder&) = delete;

  // Creates the file, writes the header and starts the writer thread.
  bool Start(const std::string& path, const imu_core::Session& header, std::string* error);

  // Sensor thread only. Never blocks. Returns false if the sample was lost
  // because the buffer is full or the recorder is not running.
  bool Push(const imu_core::ImuSample& sample);

  // Stops the writer thread after it writes all queued samples, and closes
  // the file. Returns false if a file write failed. Safe to call twice.
  // Stop the producer (the sensor source) before you call Stop. A Push
  // that runs at the same time as Stop can be lost.
  bool Stop();

  // Any thread.
  LiveSnapshot Snapshot() const;

  bool running() const { return running_.load(std::memory_order_acquire); }

 private:
  struct SensorAccumulator {
    std::array<imu_core::RunningStats, 3> axes;
    std::int64_t first_ns = 0;
    std::int64_t last_ns = 0;
  };

  void WriterLoop();
  // Writer thread: writes one sample and updates the statistics.
  void Consume(const imu_core::ImuSample& sample);
  // Writer thread: copies the statistics into snapshot_ under the mutex.
  void PublishSnapshot();

  SpscRingBuffer<imu_core::ImuSample, kRingCapacity> ring_;
  imu_core::SessionFileWriter writer_;
  std::thread writer_thread_;
  std::atomic<bool> running_{false};
  std::atomic<bool> stop_requested_{false};
  std::atomic<std::uint64_t> overflow_{0};

  // Writer thread state.
  SensorAccumulator accel_;
  SensorAccumulator gyro_;
  bool write_failed_ = false;
  std::int64_t start_steady_ns_ = 0;

  mutable std::mutex snapshot_mutex_;
  LiveSnapshot snapshot_;
};

}  // namespace capture

#endif  // CAPTURE_SESSION_RECORDER_H_
