// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// JNI bridge between the Java UI (NativeBridge.java) and the native
// capture code. The Java side calls these functions from the UI thread
// and from one worker thread. A mutex protects the global state.

#include <jni.h>

#include <cstdarg>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>

#include "capture/android_imu_source.h"
#include "capture/session_recorder.h"
#include "imu_core/analyzer.h"
#include "imu_core/report_format.h"
#include "imu_core/session_file.h"

namespace {

std::mutex g_mutex;
std::unique_ptr<capture::AndroidImuSource> g_source;
std::unique_ptr<capture::SessionRecorder> g_recorder;
std::string g_path;

std::string ToStdString(JNIEnv* env, jstring value) {
  if (value == nullptr) return std::string();
  const char* chars = env->GetStringUTFChars(value, nullptr);
  std::string result = chars != nullptr ? chars : "";
  if (chars != nullptr) env->ReleaseStringUTFChars(value, chars);
  return result;
}

jstring ToJString(JNIEnv* env, const std::string& value) {
  return env->NewStringUTF(value.c_str());
}

std::string Format(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
std::string Format(const char* fmt, ...) {
  char buffer[512];
  va_list args;
  va_start(args, fmt);
  std::vsnprintf(buffer, sizeof(buffer), fmt, args);
  va_end(args);
  return buffer;
}

std::string DescribeLive(const char* name, const capture::LiveSensorStats& s) {
  return Format(
      "%s: %llu samples, %.1f Hz\n  mean (%+.4f, %+.4f, %+.4f)\n"
      "  std  (%.5f, %.5f, %.5f)\n",
      name, static_cast<unsigned long long>(s.count), s.rate_hz, s.mean[0], s.mean[1], s.mean[2],
      s.stddev[0], s.stddev[1], s.stddev[2]);
}

std::string DescribeSnapshot(const capture::LiveSnapshot& snap) {
  std::string text = Format("%s: %.1f s, %.2f MB written\n", snap.running ? "Recording" : "Stopped",
                            snap.elapsed_s, static_cast<double>(snap.bytes_written) / 1e6);
  text += DescribeLive("accelerometer (m/s^2)", snap.accel);
  text += DescribeLive("gyroscope (rad/s)", snap.gyro);
  text += Format("Lost in ring buffer: %llu\n", static_cast<unsigned long long>(snap.overflow));
  if (snap.write_failed) text += "ERROR: a file write failed (disk full?)\n";
  return text;
}

}  // namespace

extern "C" {

JNIEXPORT jstring JNICALL Java_io_github_marcejara_imubench_NativeBridge_nativeListSensors(
    JNIEnv* env, jclass /*clazz*/, jstring package_name) {
  const auto sensors = capture::AndroidImuSource::QuerySensors(ToStdString(env, package_name));
  if (sensors.empty()) {
    return ToJString(env, "No accelerometer or gyroscope is available to apps on this device.");
  }
  std::string text;
  for (const imu_core::SensorInfo& s : sensors) {
    text += Format("%s: %s (%s)\n  resolution %g, min delay %d us (max %.0f Hz), FIFO %d\n",
                   imu_core::SensorTypeName(s.type), s.name.c_str(), s.vendor.c_str(),
                   static_cast<double>(s.resolution), s.min_delay_us,
                   s.min_delay_us > 0 ? 1e6 / s.min_delay_us : 0.0, s.fifo_max_event_count);
  }
  return ToJString(env, text);
}

// Returns null on success, or an error message.
JNIEXPORT jstring JNICALL Java_io_github_marcejara_imubench_NativeBridge_nativeStart(
    JNIEnv* env, jclass /*clazz*/, jstring package_name, jstring output_path, jint rate_hz,
    jstring manufacturer, jstring model, jstring os_version, jint sdk_int, jstring session_id,
    jlong start_unix_ms, jfloat accel_max_range, jfloat gyro_max_range, jstring notes) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_recorder != nullptr && g_recorder->running()) {
    return ToJString(env, "A capture is already running.");
  }
  const std::string package = ToStdString(env, package_name);

  imu_core::Session header;
  header.session_id = ToStdString(env, session_id);
  header.start_unix_ms = start_unix_ms;
  header.requested_rate_hz = rate_hz;
  header.notes = ToStdString(env, notes);
  header.device.manufacturer = ToStdString(env, manufacturer);
  header.device.model = ToStdString(env, model);
  header.device.os_version = ToStdString(env, os_version);
  header.device.sdk_int = sdk_int;
  header.device.sensors = capture::AndroidImuSource::QuerySensors(package);
  for (imu_core::SensorInfo& s : header.device.sensors) {
    s.max_range = s.type == imu_core::SensorType::kAccelerometer ? accel_max_range : gyro_max_range;
  }

  g_path = ToStdString(env, output_path);
  g_recorder = std::make_unique<capture::SessionRecorder>();
  std::string error;
  if (!g_recorder->Start(g_path, header, &error)) {
    g_recorder.reset();
    return ToJString(env, error);
  }

  capture::AndroidImuSource::Options options;
  options.package_name = package;
  options.rate_hz = rate_hz;
  g_source = std::make_unique<capture::AndroidImuSource>();
  capture::SessionRecorder* recorder = g_recorder.get();
  if (!g_source->Start(
          options, [recorder](const imu_core::ImuSample& s) { recorder->Push(s); }, &error)) {
    g_source.reset();
    g_recorder->Stop();
    g_recorder.reset();
    std::remove(g_path.c_str());
    return ToJString(env, error);
  }
  return nullptr;
}

JNIEXPORT jstring JNICALL
Java_io_github_marcejara_imubench_NativeBridge_nativeLiveStatus(JNIEnv* env, jclass /*clazz*/) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_recorder == nullptr) return ToJString(env, "Idle.");
  return ToJString(env, DescribeSnapshot(g_recorder->Snapshot()));
}

// Stops the capture. Returns a summary, or an error message that starts
// with "ERROR".
JNIEXPORT jstring JNICALL
Java_io_github_marcejara_imubench_NativeBridge_nativeStop(JNIEnv* env, jclass /*clazz*/) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_recorder == nullptr) return ToJString(env, "ERROR: no capture is running.");
  // Stop the producer first, so that no Push runs during the final drain.
  if (g_source != nullptr) g_source->Stop();
  g_source.reset();
  const bool ok = g_recorder->Stop();
  std::string text = DescribeSnapshot(g_recorder->Snapshot());
  g_recorder.reset();
  if (!ok) text = "ERROR: the session file is incomplete.\n" + text;
  return ToJString(env, text + "File: " + g_path + "\n");
}

JNIEXPORT jstring JNICALL Java_io_github_marcejara_imubench_NativeBridge_nativeAnalyze(
    JNIEnv* env, jclass /*clazz*/, jstring path, jboolean json) {
  imu_core::Session session;
  std::string error;
  if (!imu_core::ReadSessionFile(ToStdString(env, path), &session, &error)) {
    return ToJString(env, "ERROR: " + error);
  }
  const imu_core::SessionReport report = imu_core::AnalyzeSession(session);
  return ToJString(env, json ? imu_core::FormatReportJson(session, report)
                             : imu_core::FormatReportText(session, report));
}

}  // extern "C"
