// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
// Verifies: REQ-MET-001 (bias), REQ-MET-002 (noise), REQ-MET-005
// (outliers), REQ-MET-006 (warnings), end to end with synthetic sessions.

#include "imu_core/analyzer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <string>

#include "imu_core/report_format.h"
#include "imu_core/synthetic.h"

namespace imu_core {
namespace {

const SensorReport* Find(const SessionReport& r, SensorType type) {
  for (const SensorReport& s : r.sensors) {
    if (s.sensor == type) return &s;
  }
  return nullptr;
}

bool HasWarningContaining(const SessionReport& r, const std::string& text) {
  for (const std::string& w : r.warnings) {
    if (w.find(text) != std::string::npos) return true;
  }
  return false;
}

TEST(AnalyzerTest, EmptySessionWarns) {
  const SessionReport r = AnalyzeSession(Session());
  EXPECT_TRUE(r.sensors.empty());
  ASSERT_EQ(r.warnings.size(), 1U);
}

TEST(AnalyzerTest, RecoversBiasNoiseAndRate) {
  SyntheticConfig config;
  config.rate_hz = 200.0;
  config.duration_s = 120.0;
  config.seed = 5;
  config.accel[0] = {0.05, 0.002, 0.0};
  config.accel[1] = {-0.10, 0.002, 0.0};
  config.accel[2] = {0.02, 0.002, 0.0};
  config.gyro[0] = {0.003, 1e-4, 0.0};
  config.gyro[1] = {-0.002, 1e-4, 0.0};
  config.gyro[2] = {0.001, 1e-4, 0.0};

  const Session session = GenerateSyntheticSession(config);
  const SessionReport r = AnalyzeSession(session);
  ASSERT_EQ(r.sensors.size(), 2U);

  const SensorReport* accel = Find(r, SensorType::kAccelerometer);
  ASSERT_NE(accel, nullptr);
  EXPECT_EQ(accel->sample_count, 24000U);
  EXPECT_NEAR(accel->jitter.nominal_rate_hz, 200.0, 0.01);
  EXPECT_NEAR(accel->axes[0].mean, 0.05, 1e-3);
  EXPECT_NEAR(accel->axes[1].mean, -0.10, 1e-3);
  EXPECT_NEAR(accel->axes[2].mean, kStandardGravity + 0.02, 1e-3);
  const double sigma = 0.002 * std::sqrt(200.0);
  EXPECT_NEAR(accel->axes[0].stddev, sigma, 0.03 * sigma);
  EXPECT_NEAR(accel->axes[0].allan_summary.noise_density, 0.002, 0.1 * 0.002);
  // Gravity error is the norm of (0.05, -0.10, g + 0.02) minus g.
  const double norm =
      std::sqrt(0.05 * 0.05 + 0.10 * 0.10 + (kStandardGravity + 0.02) * (kStandardGravity + 0.02));
  EXPECT_NEAR(accel->gravity_error, norm - kStandardGravity, 1e-3);

  const SensorReport* gyro = Find(r, SensorType::kGyroscope);
  ASSERT_NE(gyro, nullptr);
  EXPECT_NEAR(gyro->axes[0].mean, 0.003, 1e-4);
  EXPECT_NEAR(gyro->axes[1].mean, -0.002, 1e-4);
  EXPECT_EQ(gyro->gravity_error, 0.0);
}

TEST(AnalyzerTest, ReportsSpikesDropsAndShortCapture) {
  SyntheticConfig config = TypicalPhoneConfig();
  config.duration_s = 30.0;
  config.accel_spikes = 4;
  config.drop_probability = 0.03;
  const SessionReport r = AnalyzeSession(GenerateSyntheticSession(config));

  const SensorReport* accel = Find(r, SensorType::kAccelerometer);
  ASSERT_NE(accel, nullptr);
  EXPECT_GE(accel->axes[0].outliers.count, 4U);
  EXPECT_GT(accel->jitter.dropped_samples, 0U);

  EXPECT_TRUE(HasWarningContaining(r, "sigma from the mean"));
  EXPECT_TRUE(HasWarningContaining(r, "samples are missing"));
  EXPECT_TRUE(HasWarningContaining(r, "record 30 to 60 min"));
}

TEST(AnalyzerTest, WarnsWhenGravityIsWrong) {
  SyntheticConfig config;
  config.duration_s = 5.0;
  config.with_gyro = false;
  config.accel_truth = {0.0, 0.0, 11.0};
  config.accel[2].noise_density = 0.001;
  const SessionReport r = AnalyzeSession(GenerateSyntheticSession(config));
  EXPECT_TRUE(HasWarningContaining(r, "gravity error"));
}

TEST(AnalyzerTest, SkipsAllanOnRequest) {
  SyntheticConfig config = TypicalPhoneConfig();
  config.duration_s = 10.0;
  AnalyzerOptions options;
  options.compute_allan = false;
  const SessionReport r = AnalyzeSession(GenerateSyntheticSession(config), options);
  ASSERT_FALSE(r.sensors.empty());
  EXPECT_TRUE(r.sensors[0].axes[0].allan.empty());
}

TEST(ReportFormatTest, OutputsContainKeyFields) {
  SyntheticConfig config = TypicalPhoneConfig();
  config.duration_s = 20.0;
  const Session session = GenerateSyntheticSession(config);
  const SessionReport r = AnalyzeSession(session);

  const std::string text = FormatReportText(session, r);
  EXPECT_NE(text.find("== accelerometer (m/s^2) =="), std::string::npos);
  EXPECT_NE(text.find("== gyroscope (rad/s) =="), std::string::npos);
  EXPECT_NE(text.find("Gravity:"), std::string::npos);

  const std::string json = FormatReportJson(session, r);
  EXPECT_EQ(json.front(), '{');
  EXPECT_NE(json.find("\"noise_density\""), std::string::npos);
  EXPECT_NE(json.find("\"dropped_samples\""), std::string::npos);

  const std::string csv = FormatAllanCsv(r);
  EXPECT_EQ(csv.rfind("sensor,axis,tau_s,adev,terms\n", 0), 0U);
  EXPECT_NE(csv.find("gyroscope,z,"), std::string::npos);
}

}  // namespace
}  // namespace imu_core
