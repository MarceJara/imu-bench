// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

#include "imu_core/analyzer.h"

#include <cmath>
#include <cstdio>

#include "imu_core/running_stats.h"

namespace imu_core {
namespace {

constexpr double kNsToS = 1e-9;

// A capture shorter than this cannot show the bias instability floor of
// a typical MEMS IMU.
constexpr double kMinAllanDurationS = 30.0 * 60.0;
// Above this gravity error the device probably moved, or the
// accelerometer has a large calibration error.
constexpr double kMaxGravityErrorMs2 = 0.5;
// Above this fraction of lost samples the timing is not reliable.
constexpr double kMaxDropFraction = 0.01;

constexpr const char* kAxisNames[3] = {"x", "y", "z"};

std::string Format(const char* fmt, double a, double b = 0.0) {
  char buffer[256];
  std::snprintf(buffer, sizeof(buffer), fmt, a, b);
  return buffer;
}

void AddWarnings(const SensorReport& r, const AnalyzerOptions& options,
                 std::vector<std::string>* warnings) {
  const std::string name = SensorTypeName(r.sensor);
  if (r.sample_count < 2) {
    warnings->push_back(name + ": fewer than 2 samples. No statistics.");
    return;
  }
  if (r.jitter.non_monotonic > 0) {
    warnings->push_back(name + ": " + std::to_string(r.jitter.non_monotonic) +
                        " timestamps did not increase. Check the capture clock.");
  }
  const double expected = static_cast<double>(r.sample_count + r.jitter.dropped_samples);
  if (expected > 0.0 &&
      static_cast<double>(r.jitter.dropped_samples) / expected > kMaxDropFraction) {
    warnings->push_back(name +
                        Format(": %.2f %% of samples are missing (gaps in the "
                               "timestamps).",
                               100.0 * static_cast<double>(r.jitter.dropped_samples) / expected));
  }
  if (r.sensor == SensorType::kAccelerometer && std::fabs(r.gravity_error) > kMaxGravityErrorMs2) {
    warnings->push_back(name + Format(": the gravity error is %+.3f m/s^2. The device moved, or "
                                      "the sensor is not calibrated.",
                                      r.gravity_error));
  }
  for (int axis = 0; axis < 3; ++axis) {
    const AxisReport& a = r.axes[static_cast<std::size_t>(axis)];
    if (a.outliers.count > 0) {
      warnings->push_back(name + " " + kAxisNames[axis] + ": " + std::to_string(a.outliers.count) +
                          Format(" samples are farther than %.1f sigma from "
                                 "the mean (spikes or movement).",
                                 options.outlier_sigma));
    }
  }
  if (options.compute_allan) {
    if (r.duration_s < kMinAllanDurationS) {
      warnings->push_back(name + Format(": the capture is %.0f s long. For the bias "
                                        "instability, record 30 to 60 min at rest.",
                                        r.duration_s));
    } else {
      for (int axis = 0; axis < 3; ++axis) {
        if (r.axes[static_cast<std::size_t>(axis)].allan_summary.minimum_at_end) {
          warnings->push_back(name + " " + kAxisNames[axis] +
                              ": the Allan curve has no minimum yet. The "
                              "bias instability is an upper limit.");
        }
      }
    }
  }
}

}  // namespace

SensorReport AnalyzeSensor(SensorType sensor, const std::vector<ImuSample>& samples,
                           const AnalyzerOptions& options) {
  SensorReport report;
  report.sensor = sensor;
  report.sample_count = samples.size();
  if (samples.empty()) return report;

  std::vector<std::int64_t> timestamps;
  timestamps.reserve(samples.size());
  for (const ImuSample& s : samples) timestamps.push_back(s.timestamp_ns);
  report.jitter = ComputeJitter(timestamps, options.gap_factor);
  report.duration_s = static_cast<double>(timestamps.back() - timestamps.front()) * kNsToS;

  std::vector<double> values(samples.size());
  double norm_squared = 0.0;
  for (std::size_t axis = 0; axis < 3; ++axis) {
    RunningStats stats;
    for (std::size_t i = 0; i < samples.size(); ++i) {
      const ImuSample& s = samples[i];
      const float v = axis == 0 ? s.x : (axis == 1 ? s.y : s.z);
      values[i] = static_cast<double>(v);
      stats.Add(values[i]);
    }
    AxisReport& a = report.axes[axis];
    a.mean = stats.mean();
    a.stddev = stats.stddev();
    a.min = stats.min();
    a.max = stats.max();
    a.outliers = FindOutliers(values, a.mean, a.stddev, options.outlier_sigma);
    if (options.compute_allan && report.jitter.p50_dt_s > 0.0) {
      a.allan = OverlappingAllanDeviation(values, report.jitter.p50_dt_s,
                                          options.allan_points_per_decade);
      a.allan_summary = SummarizeAllan(a.allan);
    }
    norm_squared += a.mean * a.mean;
  }
  report.mean_norm = std::sqrt(norm_squared);
  if (sensor == SensorType::kAccelerometer) {
    report.gravity_error = report.mean_norm - options.gravity;
  }
  return report;
}

SessionReport AnalyzeSession(const Session& session, const AnalyzerOptions& options) {
  SessionReport report;
  std::vector<ImuSample> accel;
  std::vector<ImuSample> gyro;
  for (const ImuSample& s : session.samples) {
    if (s.sensor == SensorType::kAccelerometer) {
      accel.push_back(s);
    } else if (s.sensor == SensorType::kGyroscope) {
      gyro.push_back(s);
    }
  }
  if (accel.empty() && gyro.empty()) {
    report.warnings.push_back("The session has no accelerometer or gyroscope samples.");
    return report;
  }
  for (const auto* stream : {&accel, &gyro}) {
    if (stream->empty()) continue;
    report.sensors.push_back(AnalyzeSensor(stream->front().sensor, *stream, options));
    AddWarnings(report.sensors.back(), options, &report.warnings);
  }
  return report;
}

}  // namespace imu_core
