// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

#include "imu_core/report_format.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace imu_core {
namespace {

constexpr double kRadToDeg = 57.29577951308232;
constexpr double kSecondsPerHour = 3600.0;
constexpr const char* kAxisNames[3] = {"x", "y", "z"};

#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 3)))
#endif
void Appendf(std::string* out, const char* fmt, ...) {
  char buffer[512];
  va_list args;
  va_start(args, fmt);
  const int n = std::vsnprintf(buffer, sizeof(buffer), fmt, args);
  va_end(args);
  if (n > 0) out->append(buffer, static_cast<std::size_t>(std::min(n, 511)));
}

std::string JsonString(const std::string& value) {
  std::string out = "\"";
  for (const char c : value) {
    switch (c) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          char escaped[8];
          std::snprintf(escaped, sizeof(escaped), "\\u%04x", static_cast<unsigned>(c));
          out += escaped;
        } else {
          out += c;
        }
    }
  }
  out += '"';
  return out;
}

std::string JsonNumber(double value) {
  if (!std::isfinite(value)) return "null";
  char buffer[32];
  std::snprintf(buffer, sizeof(buffer), "%.9g", value);
  return buffer;
}

void AppendSensorText(const SensorReport& r, std::string* out) {
  const char* unit = SensorUnit(r.sensor);
  const JitterStats& j = r.jitter;
  Appendf(out, "\n== %s (%s) ==\n", SensorTypeName(r.sensor), unit);
  Appendf(out, "Samples:   %zu over %.1f s\n", r.sample_count, r.duration_s);
  if (r.sample_count < 2) return;

  Appendf(out, "Rate:      nominal %.2f Hz, effective %.2f Hz\n", j.nominal_rate_hz,
          j.effective_rate_hz);
  Appendf(out,
          "Interval:  mean %.4f ms, p50 %.4f ms, p99 %.4f ms, max %.3f ms, "
          "stddev %.4f ms\n",
          j.mean_dt_s * 1e3, j.p50_dt_s * 1e3, j.p99_dt_s * 1e3, j.max_dt_s * 1e3,
          j.stddev_dt_s * 1e3);
  const double expected = static_cast<double>(r.sample_count + j.dropped_samples);
  Appendf(out, "Lost:      %llu samples (%.3f %%), non-monotonic: %llu\n",
          static_cast<unsigned long long>(j.dropped_samples),
          expected > 0 ? 100.0 * static_cast<double>(j.dropped_samples) / expected : 0.0,
          static_cast<unsigned long long>(j.non_monotonic));

  Appendf(out, "\n%-4s %13s %12s %13s %13s %8s %16s %16s %9s\n", "axis", "mean (bias)", "stddev",
          "min", "max", "outliers", "noise density", "bias instab.", "at tau");
  for (std::size_t i = 0; i < 3; ++i) {
    const AxisReport& a = r.axes[i];
    Appendf(out, "%-4s %+13.6f %12.6f %+13.6f %+13.6f %8zu %16.3e %16.3e %8.1fs\n", kAxisNames[i],
            a.mean, a.stddev, a.min, a.max, a.outliers.count, a.allan_summary.noise_density,
            a.allan_summary.bias_instability, a.allan_summary.bias_instability_tau_s);
  }
  Appendf(out, "Units: %s; noise density in %s/sqrt(Hz).\n", unit, unit);

  if (r.sensor == SensorType::kAccelerometer) {
    Appendf(out, "Gravity:   |mean| = %.5f m/s^2, error vs %.5f = %+.5f m/s^2\n", r.mean_norm,
            r.mean_norm - r.gravity_error, r.gravity_error);
  } else if (r.sensor == SensorType::kGyroscope) {
    Appendf(out, "Bias (deg/h):        x %+.1f  y %+.1f  z %+.1f\n",
            r.axes[0].mean * kRadToDeg * kSecondsPerHour,
            r.axes[1].mean * kRadToDeg * kSecondsPerHour,
            r.axes[2].mean * kRadToDeg * kSecondsPerHour);
    Appendf(out, "Bias instab. (deg/h): x %.2f  y %.2f  z %.2f\n",
            r.axes[0].allan_summary.bias_instability * kRadToDeg * kSecondsPerHour,
            r.axes[1].allan_summary.bias_instability * kRadToDeg * kSecondsPerHour,
            r.axes[2].allan_summary.bias_instability * kRadToDeg * kSecondsPerHour);
    // Angle random walk: deg/sqrt(h) = (rad/s/sqrt(Hz)) * deg/rad * 60.
    Appendf(out, "ARW (deg/sqrt(h)):   x %.4f  y %.4f  z %.4f\n",
            r.axes[0].allan_summary.noise_density * kRadToDeg * 60.0,
            r.axes[1].allan_summary.noise_density * kRadToDeg * 60.0,
            r.axes[2].allan_summary.noise_density * kRadToDeg * 60.0);
  }
}

void AppendSensorJson(const SensorReport& r, std::string* out) {
  const JitterStats& j = r.jitter;
  *out += "{\"sensor\":" + JsonString(SensorTypeName(r.sensor));
  *out += ",\"unit\":" + JsonString(SensorUnit(r.sensor));
  *out += ",\"sample_count\":" + std::to_string(r.sample_count);
  *out += ",\"duration_s\":" + JsonNumber(r.duration_s);
  *out += ",\"jitter\":{";
  *out += "\"interval_count\":" + std::to_string(j.interval_count);
  *out += ",\"mean_dt_s\":" + JsonNumber(j.mean_dt_s);
  *out += ",\"stddev_dt_s\":" + JsonNumber(j.stddev_dt_s);
  *out += ",\"p50_dt_s\":" + JsonNumber(j.p50_dt_s);
  *out += ",\"p99_dt_s\":" + JsonNumber(j.p99_dt_s);
  *out += ",\"min_dt_s\":" + JsonNumber(j.min_dt_s);
  *out += ",\"max_dt_s\":" + JsonNumber(j.max_dt_s);
  *out += ",\"nominal_rate_hz\":" + JsonNumber(j.nominal_rate_hz);
  *out += ",\"effective_rate_hz\":" + JsonNumber(j.effective_rate_hz);
  *out += ",\"dropped_samples\":" + std::to_string(j.dropped_samples);
  *out += ",\"non_monotonic\":" + std::to_string(j.non_monotonic);
  *out += "},\"axes\":[";
  for (std::size_t i = 0; i < 3; ++i) {
    const AxisReport& a = r.axes[i];
    if (i > 0) *out += ',';
    *out += "{\"axis\":" + JsonString(kAxisNames[i]);
    *out += ",\"mean\":" + JsonNumber(a.mean);
    *out += ",\"stddev\":" + JsonNumber(a.stddev);
    *out += ",\"min\":" + JsonNumber(a.min);
    *out += ",\"max\":" + JsonNumber(a.max);
    *out += ",\"outliers\":{\"threshold_sigma\":" + JsonNumber(a.outliers.threshold_sigma);
    *out += ",\"count\":" + std::to_string(a.outliers.count) + ",\"first_indices\":[";
    for (std::size_t k = 0; k < a.outliers.first_indices.size(); ++k) {
      if (k > 0) *out += ',';
      *out += std::to_string(a.outliers.first_indices[k]);
    }
    *out += "]},\"allan\":{";
    *out += "\"noise_density\":" + JsonNumber(a.allan_summary.noise_density);
    *out += ",\"white_noise_points\":" + std::to_string(a.allan_summary.white_noise_points);
    *out += ",\"adev_at_1s\":" + JsonNumber(a.allan_summary.adev_at_1s);
    *out += ",\"bias_instability\":" + JsonNumber(a.allan_summary.bias_instability);
    *out += ",\"bias_instability_tau_s\":" + JsonNumber(a.allan_summary.bias_instability_tau_s);
    *out +=
        std::string(",\"minimum_at_end\":") + (a.allan_summary.minimum_at_end ? "true" : "false");
    *out += ",\"curve\":[";
    for (std::size_t k = 0; k < a.allan.size(); ++k) {
      if (k > 0) *out += ',';
      *out += "[" + JsonNumber(a.allan[k].tau_s) + "," + JsonNumber(a.allan[k].adev) + "]";
    }
    *out += "]}}";
  }
  *out += "],\"mean_norm\":" + JsonNumber(r.mean_norm);
  *out += ",\"gravity_error\":" + JsonNumber(r.gravity_error);
  *out += "}";
}

}  // namespace

std::string FormatReportText(const Session& session, const SessionReport& report) {
  std::string out;
  Appendf(&out, "imu-bench report (schema v%u)\n", session.schema_version);
  Appendf(&out, "Session:   %s\n", session.session_id.c_str());
  Appendf(&out, "Device:    %s %s, OS %s, SDK %d\n", session.device.manufacturer.c_str(),
          session.device.model.c_str(), session.device.os_version.c_str(), session.device.sdk_int);
  Appendf(&out, "Requested: %d Hz\n", session.requested_rate_hz);
  for (const SensorInfo& s : session.device.sensors) {
    Appendf(&out, "Sensor:    %s: %s (%s), range %.3g, resolution %.3g, min delay %d us\n",
            SensorTypeName(s.type), s.name.c_str(), s.vendor.c_str(),
            static_cast<double>(s.max_range), static_cast<double>(s.resolution), s.min_delay_us);
  }
  for (const SensorReport& r : report.sensors) AppendSensorText(r, &out);
  if (!report.warnings.empty()) {
    out += "\nWarnings:\n";
    for (const std::string& w : report.warnings) out += "  - " + w + "\n";
  }
  return out;
}

std::string FormatReportJson(const Session& session, const SessionReport& report) {
  std::string out = "{";
  out += "\"schema_version\":" + std::to_string(session.schema_version);
  out += ",\"session_id\":" + JsonString(session.session_id);
  out += ",\"start_unix_ms\":" + std::to_string(session.start_unix_ms);
  out += ",\"requested_rate_hz\":" + std::to_string(session.requested_rate_hz);
  out += ",\"device\":{\"manufacturer\":" + JsonString(session.device.manufacturer);
  out += ",\"model\":" + JsonString(session.device.model);
  out += ",\"os_version\":" + JsonString(session.device.os_version);
  out += ",\"sdk_int\":" + std::to_string(session.device.sdk_int) + "}";
  out += ",\"sensors\":[";
  for (std::size_t i = 0; i < report.sensors.size(); ++i) {
    if (i > 0) out += ',';
    AppendSensorJson(report.sensors[i], &out);
  }
  out += "],\"warnings\":[";
  for (std::size_t i = 0; i < report.warnings.size(); ++i) {
    if (i > 0) out += ',';
    out += JsonString(report.warnings[i]);
  }
  out += "]}\n";
  return out;
}

std::string FormatAllanCsv(const SessionReport& report) {
  std::string out = "sensor,axis,tau_s,adev,terms\n";
  for (const SensorReport& r : report.sensors) {
    for (std::size_t i = 0; i < 3; ++i) {
      for (const AllanPoint& p : r.axes[i].allan) {
        Appendf(&out, "%s,%s,%.9g,%.9g,%zu\n", SensorTypeName(r.sensor), kAxisNames[i], p.tau_s,
                p.adev, p.terms);
      }
    }
  }
  return out;
}

}  // namespace imu_core
