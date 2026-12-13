// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
// Verifies: REQ-FMT-001 (protobuf wire format), REQ-FMT-002 (streaming
// writes), REQ-FMT-003 (schema_version check), REQ-FMT-004 (unknown fields).

#include "imu_core/session_codec.h"

#include <gtest/gtest.h>

#include <cstdio>
#include <string>

#include "imu_core/session_file.h"
#include "imu_core/synthetic.h"

namespace imu_core {
namespace {

Session SmallSession() {
  Session s;
  s.session_id = "abc";
  s.start_unix_ms = 1'765'000'000'000;
  s.requested_rate_hz = 400;
  s.device.manufacturer = "ACME";
  s.device.model = "Phone 1";
  s.device.os_version = "15";
  s.device.sdk_int = 35;
  SensorInfo accel;
  accel.type = SensorType::kAccelerometer;
  accel.name = "BMI260 Accelerometer";
  accel.vendor = "Bosch";
  accel.resolution = 0.0024F;
  accel.max_range = 78.45F;
  accel.min_delay_us = 2500;
  accel.fifo_max_event_count = 3000;
  s.device.sensors.push_back(accel);
  s.notes = "flat on desk";
  s.samples.push_back({SensorType::kAccelerometer, 123456789, 0.1F, -0.2F, 9.8F});
  s.samples.push_back({SensorType::kGyroscope, 123456790, 0.0F, -0.0F, 1e-3F});
  return s;
}

void ExpectEqual(const Session& a, const Session& b) {
  EXPECT_EQ(a.schema_version, b.schema_version);
  EXPECT_EQ(a.session_id, b.session_id);
  EXPECT_EQ(a.start_unix_ms, b.start_unix_ms);
  EXPECT_EQ(a.requested_rate_hz, b.requested_rate_hz);
  EXPECT_EQ(a.notes, b.notes);
  EXPECT_EQ(a.device.manufacturer, b.device.manufacturer);
  EXPECT_EQ(a.device.model, b.device.model);
  EXPECT_EQ(a.device.os_version, b.device.os_version);
  EXPECT_EQ(a.device.sdk_int, b.device.sdk_int);
  ASSERT_EQ(a.device.sensors.size(), b.device.sensors.size());
  for (std::size_t i = 0; i < a.device.sensors.size(); ++i) {
    const SensorInfo& x = a.device.sensors[i];
    const SensorInfo& y = b.device.sensors[i];
    EXPECT_EQ(x.type, y.type);
    EXPECT_EQ(x.name, y.name);
    EXPECT_EQ(x.vendor, y.vendor);
    EXPECT_EQ(x.resolution, y.resolution);
    EXPECT_EQ(x.max_range, y.max_range);
    EXPECT_EQ(x.min_delay_us, y.min_delay_us);
    EXPECT_EQ(x.fifo_max_event_count, y.fifo_max_event_count);
  }
  ASSERT_EQ(a.samples.size(), b.samples.size());
  for (std::size_t i = 0; i < a.samples.size(); ++i) {
    EXPECT_EQ(a.samples[i].sensor, b.samples[i].sensor);
    EXPECT_EQ(a.samples[i].timestamp_ns, b.samples[i].timestamp_ns);
    EXPECT_EQ(a.samples[i].x, b.samples[i].x);
    EXPECT_EQ(a.samples[i].y, b.samples[i].y);
    EXPECT_EQ(a.samples[i].z, b.samples[i].z);
  }
}

TEST(SessionCodecTest, RoundTrip) {
  const Session in = SmallSession();
  Session out;
  std::string error;
  ASSERT_TRUE(DecodeSession(EncodeSession(in), &out, &error)) << error;
  ExpectEqual(in, out);
}

// Golden bytes, checked by hand against the protobuf encoding rules.
TEST(SessionCodecTest, SampleRecordGoldenBytes) {
  std::string out;
  AppendSampleRecord({SensorType::kGyroscope, 300, 1.0F, 0.0F, -2.0F}, &out);
  const std::string expected(
      "\x32\x0f"               // field 6 (samples), wire type 2, length 15
      "\x08\x02"               // sensor = 2
      "\x10\xac\x02"           // timestamp_ns = 300
      "\x1d\x00\x00\x80\x3f"   // x = 1.0f
                               // y = 0.0f is the default: not written
      "\x2d\x00\x00\x00\xc0",  // z = -2.0f
      17);
  EXPECT_EQ(out, expected);
}

TEST(SessionCodecTest, NegativeInt32UsesTenByteVarint) {
  Session s;
  s.requested_rate_hz = -1;
  const std::string bytes = EncodeSession(s);
  // ... 0x28 (field 5, varint) followed by 0xff x9 and 0x01.
  const std::string expected_tail("\x28\xff\xff\xff\xff\xff\xff\xff\xff\xff\x01", 11);
  ASSERT_GE(bytes.size(), expected_tail.size());
  EXPECT_NE(bytes.find(expected_tail), std::string::npos);
  Session out;
  std::string error;
  ASSERT_TRUE(DecodeSession(bytes, &out, &error)) << error;
  EXPECT_EQ(out.requested_rate_hz, -1);
}

TEST(SessionCodecTest, StreamingHeaderPlusRecordsEqualsFullSession) {
  Session in = SmallSession();
  std::string stream;
  EncodeSessionHeader(in, &stream);
  for (const ImuSample& s : in.samples) AppendSampleRecord(s, &stream);
  Session out;
  std::string error;
  ASSERT_TRUE(DecodeSession(stream, &out, &error)) << error;
  ExpectEqual(in, out);
}

TEST(SessionCodecTest, SkipsUnknownFields) {
  std::string bytes = EncodeSession(SmallSession());
  // Field 15 varint, field 16 fixed64, field 17 length-delimited, field 18
  // fixed32. A newer writer could add fields like these.
  bytes += std::string("\x78\x05", 2);
  bytes += std::string("\x81\x01\x01\x02\x03\x04\x05\x06\x07\x08", 10);
  bytes += std::string("\x8a\x01\x03xyz", 6);
  bytes += std::string("\x95\x01\x01\x02\x03\x04", 6);
  Session out;
  std::string error;
  ASSERT_TRUE(DecodeSession(bytes, &out, &error)) << error;
  ExpectEqual(SmallSession(), out);
}

TEST(SessionCodecTest, RejectsTruncatedData) {
  const std::string bytes = EncodeSession(SmallSession());
  Session out;
  std::string error;
  EXPECT_FALSE(DecodeSession(bytes.substr(0, bytes.size() - 3), &out, &error));
  EXPECT_FALSE(error.empty());
}

TEST(SessionCodecTest, RejectsMissingAndNewerSchemaVersion) {
  Session s = SmallSession();
  Session out;
  std::string error;

  s.schema_version = 0;
  EXPECT_FALSE(DecodeSession(EncodeSession(s), &out, &error));
  EXPECT_NE(error.find("missing"), std::string::npos);

  s.schema_version = kSchemaVersion + 1;
  EXPECT_FALSE(DecodeSession(EncodeSession(s), &out, &error));
  EXPECT_NE(error.find("newer"), std::string::npos);
}

TEST(SessionFileTest, WriterAndReaderRoundTrip) {
  SyntheticConfig config = TypicalPhoneConfig();
  config.duration_s = 30.0;  // ~12000 samples: several buffer flushes.
  const Session in = GenerateSyntheticSession(config);

  const std::string path = ::testing::TempDir() + "session_file_test.imupb";
  SessionFileWriter writer;
  std::string error;
  ASSERT_TRUE(writer.Open(path, in, &error)) << error;
  for (const ImuSample& s : in.samples) ASSERT_TRUE(writer.Append(s));
  EXPECT_EQ(writer.samples_written(), in.samples.size());
  ASSERT_TRUE(writer.Close());

  Session out;
  ASSERT_TRUE(ReadSessionFile(path, &out, &error)) << error;
  ExpectEqual(in, out);
  std::remove(path.c_str());
}

TEST(SessionFileTest, ReportsMissingFile) {
  Session out;
  std::string error;
  EXPECT_FALSE(ReadSessionFile("/this/path/does/not/exist.imupb", &out, &error));
  EXPECT_NE(error.find("cannot open"), std::string::npos);
}

}  // namespace
}  // namespace imu_core
