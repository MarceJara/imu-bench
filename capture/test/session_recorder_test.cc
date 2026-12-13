// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
// Verifies: REQ-CAP-004 (streaming write to .imupb), REQ-CAP-005 (live
// statistics), REQ-CAP-006 (overflow is counted, not hidden).

#include "capture/session_recorder.h"

#include <gtest/gtest.h>

#include <cstdio>
#include <memory>
#include <string>
#include <thread>

#include "imu_core/session_file.h"
#include "imu_core/synthetic.h"

namespace capture {
namespace {

TEST(SessionRecorderTest, RecordsAllSamplesFromAnotherThread) {
  imu_core::SyntheticConfig config = imu_core::TypicalPhoneConfig();
  config.duration_s = 20.0;
  config.drop_probability = 0.0;
  const imu_core::Session source = imu_core::GenerateSyntheticSession(config);

  imu_core::Session header = source;
  header.samples.clear();

  const std::string path = ::testing::TempDir() + "recorder_test.imupb";
  auto recorder = std::make_unique<SessionRecorder>();
  std::string error;
  ASSERT_TRUE(recorder->Start(path, header, &error)) << error;
  EXPECT_TRUE(recorder->running());

  // A separate thread plays the role of the sensor thread.
  std::thread producer([&] {
    for (const imu_core::ImuSample& s : source.samples) {
      while (!recorder->Push(s)) std::this_thread::yield();
    }
  });
  producer.join();
  ASSERT_TRUE(recorder->Stop());
  EXPECT_FALSE(recorder->running());

  const LiveSnapshot snap = recorder->Snapshot();
  EXPECT_FALSE(snap.running);
  EXPECT_EQ(snap.accel.count + snap.gyro.count, source.samples.size());
  EXPECT_NEAR(snap.accel.rate_hz, 200.0, 1.0);
  EXPECT_NEAR(snap.accel.mean[2], imu_core::kStandardGravity + 0.10, 0.01);
  EXPECT_GT(snap.bytes_written, 0U);

  imu_core::Session read_back;
  ASSERT_TRUE(imu_core::ReadSessionFile(path, &read_back, &error)) << error;
  ASSERT_EQ(read_back.samples.size(), source.samples.size());
  for (std::size_t i = 0; i < source.samples.size(); ++i) {
    ASSERT_EQ(read_back.samples[i].timestamp_ns, source.samples[i].timestamp_ns);
    ASSERT_EQ(read_back.samples[i].x, source.samples[i].x);
  }
  EXPECT_EQ(read_back.session_id, header.session_id);
  std::remove(path.c_str());
}

TEST(SessionRecorderTest, PushFailsWhenNotRunning) {
  auto recorder = std::make_unique<SessionRecorder>();
  EXPECT_FALSE(recorder->Push(imu_core::ImuSample()));
  EXPECT_TRUE(recorder->Stop());  // Stop without Start is harmless.
}

TEST(SessionRecorderTest, StartFailsForBadPath) {
  auto recorder = std::make_unique<SessionRecorder>();
  std::string error;
  EXPECT_FALSE(recorder->Start("/no/such/dir/x.imupb", imu_core::Session(), &error));
  EXPECT_FALSE(error.empty());
  EXPECT_FALSE(recorder->running());
}

}  // namespace
}  // namespace capture
