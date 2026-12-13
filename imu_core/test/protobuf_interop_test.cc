// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
// Verifies: REQ-FMT-001. The small codec and libprotobuf must agree, in
// both directions, on the bytes of proto/imu_session.proto.
//
// Bazel only: bazel test //imu_core:protobuf_interop_test

#include <gtest/gtest.h>

#include <string>

#include "imu_core/session_codec.h"
#include "imu_core/synthetic.h"
#include "proto/imu_session.pb.h"

namespace imu_core {
namespace {

Session MakeSession() {
  SyntheticConfig config = TypicalPhoneConfig();
  config.duration_s = 2.0;
  Session s = GenerateSyntheticSession(config);
  s.start_unix_ms = 1'765'000'000'123;
  s.device.sdk_int = 34;
  s.requested_rate_hz = -5;  // Negative int32: the 10-byte varint case.
  s.samples.push_back({SensorType::kGyroscope, 0, 0.0F, -0.0F, 0.0F});  // Defaults.
  return s;
}

TEST(ProtobufInteropTest, LibprotobufParsesOurBytes) {
  const Session in = MakeSession();
  imu_bench::v1::Session pb;
  ASSERT_TRUE(pb.ParseFromString(EncodeSession(in)));

  EXPECT_EQ(pb.schema_version(), in.schema_version);
  EXPECT_EQ(pb.session_id(), in.session_id);
  EXPECT_EQ(pb.start_unix_ms(), in.start_unix_ms);
  EXPECT_EQ(pb.requested_rate_hz(), in.requested_rate_hz);
  EXPECT_EQ(pb.notes(), in.notes);
  EXPECT_EQ(pb.device().model(), in.device.model);
  EXPECT_EQ(pb.device().sdk_int(), in.device.sdk_int);
  ASSERT_EQ(pb.device().sensors_size(), static_cast<int>(in.device.sensors.size()));
  EXPECT_EQ(pb.device().sensors(0).name(), in.device.sensors[0].name);
  EXPECT_EQ(pb.device().sensors(0).max_range(), in.device.sensors[0].max_range);
  ASSERT_EQ(pb.samples_size(), static_cast<int>(in.samples.size()));
  for (int i = 0; i < pb.samples_size(); ++i) {
    const ImuSample& s = in.samples[static_cast<std::size_t>(i)];
    EXPECT_EQ(static_cast<int>(pb.samples(i).sensor()), static_cast<int>(s.sensor));
    EXPECT_EQ(pb.samples(i).timestamp_ns(), s.timestamp_ns);
    EXPECT_EQ(pb.samples(i).x(), s.x);
    EXPECT_EQ(pb.samples(i).y(), s.y);
    EXPECT_EQ(pb.samples(i).z(), s.z);
  }
}

// Same bytes, not only the same values: the codec follows the canonical
// field order and default-value rules of libprotobuf.
TEST(ProtobufInteropTest, SameBytesAsLibprotobuf) {
  const Session in = MakeSession();
  const std::string ours = EncodeSession(in);
  imu_bench::v1::Session pb;
  ASSERT_TRUE(pb.ParseFromString(ours));
  std::string theirs;
  ASSERT_TRUE(pb.SerializeToString(&theirs));
  EXPECT_EQ(ours, theirs);
}

TEST(ProtobufInteropTest, WeParseLibprotobufBytes) {
  imu_bench::v1::Session pb;
  pb.set_schema_version(1);
  pb.set_session_id("from-libprotobuf");
  pb.set_requested_rate_hz(400);
  pb.mutable_device()->set_manufacturer("ACME");
  auto* sensor = pb.mutable_device()->add_sensors();
  sensor->set_type(imu_bench::v1::SENSOR_TYPE_GYROSCOPE);
  sensor->set_min_delay_us(2500);
  auto* sample = pb.add_samples();
  sample->set_sensor(imu_bench::v1::SENSOR_TYPE_ACCELEROMETER);
  sample->set_timestamp_ns(987654321012345);
  sample->set_x(1.5F);
  sample->set_z(-9.75F);

  Session out;
  std::string error;
  ASSERT_TRUE(DecodeSession(pb.SerializeAsString(), &out, &error)) << error;
  EXPECT_EQ(out.session_id, "from-libprotobuf");
  EXPECT_EQ(out.requested_rate_hz, 400);
  EXPECT_EQ(out.device.manufacturer, "ACME");
  ASSERT_EQ(out.device.sensors.size(), 1U);
  EXPECT_EQ(out.device.sensors[0].type, SensorType::kGyroscope);
  EXPECT_EQ(out.device.sensors[0].min_delay_us, 2500);
  ASSERT_EQ(out.samples.size(), 1U);
  EXPECT_EQ(out.samples[0].timestamp_ns, 987654321012345);
  EXPECT_EQ(out.samples[0].x, 1.5F);
  EXPECT_EQ(out.samples[0].y, 0.0F);
  EXPECT_EQ(out.samples[0].z, -9.75F);
}

}  // namespace
}  // namespace imu_core
