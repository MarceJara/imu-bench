// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Protobuf wire format reference:
// https://protobuf.dev/programming-guides/encoding/
//
// Rules that this encoder follows to give the same bytes as libprotobuf:
//  - Fields are written in field number order.
//  - proto3 scalar fields with the default value (0, empty string) are not
//    written. A float is written if its bit pattern is not zero, so -0.0
//    is written.
//  - int32 and int64 values are varints of the 64-bit two's complement,
//    so a negative value takes 10 bytes.
//  - Floats are 4 bytes, little-endian (wire type 5).

#include "imu_core/session_codec.h"

#include <cstdint>
#include <cstring>

namespace imu_core {
namespace {

enum WireType : std::uint32_t {
  kVarint = 0,
  kFixed64 = 1,
  kLengthDelimited = 2,
  kStartGroup = 3,
  kEndGroup = 4,
  kFixed32 = 5,
};

// Field numbers of the nested messages.
namespace sample_fields {
constexpr int kSensor = 1;
constexpr int kTimestampNs = 2;
constexpr int kX = 3;
constexpr int kY = 4;
constexpr int kZ = 5;
}  // namespace sample_fields

namespace sensor_info_fields {
constexpr int kType = 1;
constexpr int kName = 2;
constexpr int kVendor = 3;
constexpr int kResolution = 4;
constexpr int kMaxRange = 5;
constexpr int kMinDelayUs = 6;
constexpr int kFifoMaxEventCount = 7;
}  // namespace sensor_info_fields

namespace device_fields {
constexpr int kManufacturer = 1;
constexpr int kModel = 2;
constexpr int kOsVersion = 3;
constexpr int kSdkInt = 4;
constexpr int kSensors = 5;
}  // namespace device_fields

// ---------------------------------------------------------------- encode

void PutVarint(std::uint64_t value, std::string* out) {
  while (value >= 0x80) {
    out->push_back(static_cast<char>((value & 0x7F) | 0x80));
    value >>= 7;
  }
  out->push_back(static_cast<char>(value));
}

void PutTag(int field, WireType type, std::string* out) {
  PutVarint((static_cast<std::uint64_t>(field) << 3) | type, out);
}

void PutInt64Field(int field, std::int64_t value, std::string* out) {
  if (value == 0) return;
  PutTag(field, kVarint, out);
  PutVarint(static_cast<std::uint64_t>(value), out);
}

void PutInt32Field(int field, std::int32_t value, std::string* out) {
  // Sign extension to 64 bits, as the protobuf spec requires.
  PutInt64Field(field, static_cast<std::int64_t>(value), out);
}

void PutUint32Field(int field, std::uint32_t value, std::string* out) {
  if (value == 0) return;
  PutTag(field, kVarint, out);
  PutVarint(value, out);
}

void PutFloatField(int field, float value, std::string* out) {
  std::uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  if (bits == 0) return;
  PutTag(field, kFixed32, out);
  for (int i = 0; i < 4; ++i) {
    out->push_back(static_cast<char>((bits >> (8 * i)) & 0xFF));
  }
}

void PutStringField(int field, const std::string& value, std::string* out) {
  if (value.empty()) return;
  PutTag(field, kLengthDelimited, out);
  PutVarint(value.size(), out);
  out->append(value);
}

// Writes a submessage field. Unlike scalars, a set submessage is written
// even if its body is empty.
void PutMessageField(int field, const std::string& body, std::string* out) {
  PutTag(field, kLengthDelimited, out);
  PutVarint(body.size(), out);
  out->append(body);
}

std::string EncodeSensorInfo(const SensorInfo& info) {
  std::string body;
  PutInt32Field(sensor_info_fields::kType, static_cast<std::int32_t>(info.type), &body);
  PutStringField(sensor_info_fields::kName, info.name, &body);
  PutStringField(sensor_info_fields::kVendor, info.vendor, &body);
  PutFloatField(sensor_info_fields::kResolution, info.resolution, &body);
  PutFloatField(sensor_info_fields::kMaxRange, info.max_range, &body);
  PutInt32Field(sensor_info_fields::kMinDelayUs, info.min_delay_us, &body);
  PutInt32Field(sensor_info_fields::kFifoMaxEventCount, info.fifo_max_event_count, &body);
  return body;
}

std::string EncodeDeviceInfo(const DeviceInfo& device) {
  std::string body;
  PutStringField(device_fields::kManufacturer, device.manufacturer, &body);
  PutStringField(device_fields::kModel, device.model, &body);
  PutStringField(device_fields::kOsVersion, device.os_version, &body);
  PutInt32Field(device_fields::kSdkInt, device.sdk_int, &body);
  for (const SensorInfo& sensor : device.sensors) {
    PutMessageField(device_fields::kSensors, EncodeSensorInfo(sensor), &body);
  }
  return body;
}

// Fields 1 to 5 of Session (the fields before `samples`).
void EncodeLeadingFields(const Session& session, std::string* out) {
  PutUint32Field(session_fields::kSchemaVersion, session.schema_version, out);
  PutStringField(session_fields::kSessionId, session.session_id, out);
  PutInt64Field(session_fields::kStartUnixMs, session.start_unix_ms, out);
  PutMessageField(session_fields::kDevice, EncodeDeviceInfo(session.device), out);
  PutInt32Field(session_fields::kRequestedRateHz, session.requested_rate_hz, out);
}

// ---------------------------------------------------------------- decode

class Reader {
 public:
  explicit Reader(std::string_view data) : data_(data) {}

  bool done() const { return pos_ >= data_.size(); }

  bool ReadVarint(std::uint64_t* value) {
    std::uint64_t result = 0;
    for (int shift = 0; shift < 64; shift += 7) {
      if (pos_ >= data_.size()) return Fail("truncated varint");
      const auto byte = static_cast<std::uint8_t>(data_[pos_++]);
      result |= static_cast<std::uint64_t>(byte & 0x7F) << shift;
      if ((byte & 0x80) == 0) {
        *value = result;
        return true;
      }
    }
    return Fail("varint longer than 10 bytes");
  }

  bool ReadFixed32(std::uint32_t* value) {
    if (data_.size() - pos_ < 4) return Fail("truncated fixed32");
    std::uint32_t result = 0;
    for (int i = 0; i < 4; ++i) {
      result |= static_cast<std::uint32_t>(
                    static_cast<std::uint8_t>(data_[pos_ + static_cast<std::size_t>(i)]))
                << (8 * i);
    }
    pos_ += 4;
    *value = result;
    return true;
  }

  bool ReadLengthDelimited(std::string_view* value) {
    std::uint64_t length = 0;
    if (!ReadVarint(&length)) return false;
    if (length > data_.size() - pos_) return Fail("truncated length-delimited field");
    *value = data_.substr(pos_, static_cast<std::size_t>(length));
    pos_ += static_cast<std::size_t>(length);
    return true;
  }

  bool ReadTag(int* field, WireType* type) {
    std::uint64_t tag = 0;
    if (!ReadVarint(&tag)) return false;
    const std::uint64_t number = tag >> 3;
    if (number == 0 || number > 0x1FFFFFFF) return Fail("invalid field number");
    *field = static_cast<int>(number);
    *type = static_cast<WireType>(tag & 0x7);
    return true;
  }

  // Skips the value of a field that this code does not know.
  bool Skip(WireType type) {
    std::uint64_t ignored = 0;
    std::uint32_t ignored32 = 0;
    std::string_view ignored_bytes;
    switch (type) {
      case kVarint:
        return ReadVarint(&ignored);
      case kFixed64:
        if (data_.size() - pos_ < 8) return Fail("truncated fixed64");
        pos_ += 8;
        return true;
      case kLengthDelimited:
        return ReadLengthDelimited(&ignored_bytes);
      case kFixed32:
        return ReadFixed32(&ignored32);
      case kStartGroup:
      case kEndGroup:
        return Fail("groups are not supported");
    }
    return Fail("invalid wire type");
  }

  const std::string& error() const { return error_; }

  bool Fail(const char* message) {
    if (error_.empty()) error_ = message;
    return false;
  }

 private:
  std::string_view data_;
  std::size_t pos_ = 0;
  std::string error_;
};

float BitsToFloat(std::uint32_t bits) {
  float value = 0.0F;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

SensorType ToSensorType(std::uint64_t raw) {
  switch (raw) {
    case 1:
      return SensorType::kAccelerometer;
    case 2:
      return SensorType::kGyroscope;
    default:
      return SensorType::kUnspecified;
  }
}

// The Decode* functions below read the known fields of one message. A
// field with an unknown number, or with an unexpected wire type, is
// skipped, as libprotobuf does.
bool DecodeSample(std::string_view bytes, ImuSample* sample, std::string* error) {
  Reader r(bytes);
  while (!r.done()) {
    int field = 0;
    WireType type = kVarint;
    if (!r.ReadTag(&field, &type)) break;
    std::uint64_t v = 0;
    std::uint32_t bits = 0;
    bool ok = true;
    if (field == sample_fields::kSensor && type == kVarint) {
      ok = r.ReadVarint(&v);
      sample->sensor = ToSensorType(v);
    } else if (field == sample_fields::kTimestampNs && type == kVarint) {
      ok = r.ReadVarint(&v);
      sample->timestamp_ns = static_cast<std::int64_t>(v);
    } else if (field == sample_fields::kX && type == kFixed32) {
      ok = r.ReadFixed32(&bits);
      sample->x = BitsToFloat(bits);
    } else if (field == sample_fields::kY && type == kFixed32) {
      ok = r.ReadFixed32(&bits);
      sample->y = BitsToFloat(bits);
    } else if (field == sample_fields::kZ && type == kFixed32) {
      ok = r.ReadFixed32(&bits);
      sample->z = BitsToFloat(bits);
    } else {
      ok = r.Skip(type);
    }
    if (!ok) break;
  }
  if (!r.error().empty()) {
    *error = "ImuSample: " + r.error();
    return false;
  }
  return true;
}

bool DecodeSensorInfo(std::string_view bytes, SensorInfo* info, std::string* error) {
  Reader r(bytes);
  while (!r.done()) {
    int field = 0;
    WireType type = kVarint;
    if (!r.ReadTag(&field, &type)) break;
    std::uint64_t v = 0;
    std::uint32_t bits = 0;
    std::string_view s;
    bool ok = true;
    if (field == sensor_info_fields::kType && type == kVarint) {
      ok = r.ReadVarint(&v);
      info->type = ToSensorType(v);
    } else if (field == sensor_info_fields::kName && type == kLengthDelimited) {
      ok = r.ReadLengthDelimited(&s);
      info->name.assign(s.data(), s.size());
    } else if (field == sensor_info_fields::kVendor && type == kLengthDelimited) {
      ok = r.ReadLengthDelimited(&s);
      info->vendor.assign(s.data(), s.size());
    } else if (field == sensor_info_fields::kResolution && type == kFixed32) {
      ok = r.ReadFixed32(&bits);
      info->resolution = BitsToFloat(bits);
    } else if (field == sensor_info_fields::kMaxRange && type == kFixed32) {
      ok = r.ReadFixed32(&bits);
      info->max_range = BitsToFloat(bits);
    } else if (field == sensor_info_fields::kMinDelayUs && type == kVarint) {
      ok = r.ReadVarint(&v);
      info->min_delay_us = static_cast<std::int32_t>(v);
    } else if (field == sensor_info_fields::kFifoMaxEventCount && type == kVarint) {
      ok = r.ReadVarint(&v);
      info->fifo_max_event_count = static_cast<std::int32_t>(v);
    } else {
      ok = r.Skip(type);
    }
    if (!ok) break;
  }
  if (!r.error().empty()) {
    *error = "SensorInfo: " + r.error();
    return false;
  }
  return true;
}

bool DecodeDeviceInfo(std::string_view bytes, DeviceInfo* device, std::string* error) {
  Reader r(bytes);
  while (!r.done()) {
    int field = 0;
    WireType type = kVarint;
    if (!r.ReadTag(&field, &type)) break;
    std::uint64_t v = 0;
    std::string_view s;
    bool ok = true;
    if (field == device_fields::kManufacturer && type == kLengthDelimited) {
      ok = r.ReadLengthDelimited(&s);
      device->manufacturer.assign(s.data(), s.size());
    } else if (field == device_fields::kModel && type == kLengthDelimited) {
      ok = r.ReadLengthDelimited(&s);
      device->model.assign(s.data(), s.size());
    } else if (field == device_fields::kOsVersion && type == kLengthDelimited) {
      ok = r.ReadLengthDelimited(&s);
      device->os_version.assign(s.data(), s.size());
    } else if (field == device_fields::kSdkInt && type == kVarint) {
      ok = r.ReadVarint(&v);
      device->sdk_int = static_cast<std::int32_t>(v);
    } else if (field == device_fields::kSensors && type == kLengthDelimited) {
      ok = r.ReadLengthDelimited(&s);
      if (ok) {
        SensorInfo info;
        if (!DecodeSensorInfo(s, &info, error)) return false;
        device->sensors.push_back(std::move(info));
      }
    } else {
      ok = r.Skip(type);
    }
    if (!ok) break;
  }
  if (!r.error().empty()) {
    *error = "DeviceInfo: " + r.error();
    return false;
  }
  return true;
}

}  // namespace

void EncodeSessionHeader(const Session& session, std::string* out) {
  EncodeLeadingFields(session, out);
  PutStringField(session_fields::kNotes, session.notes, out);
}

void AppendSampleRecord(const ImuSample& sample, std::string* out) {
  // An ImuSample body is at most 2 + 11 + 3 * 5 = 28 bytes, so the length
  // always fits in one varint byte. Encode the body in a small local
  // buffer to avoid a heap allocation per sample.
  char body[32];
  std::size_t size = 0;
  auto put_byte = [&](std::uint8_t b) { body[size++] = static_cast<char>(b); };
  auto put_varint = [&](std::uint64_t v) {
    while (v >= 0x80) {
      put_byte(static_cast<std::uint8_t>((v & 0x7F) | 0x80));
      v >>= 7;
    }
    put_byte(static_cast<std::uint8_t>(v));
  };
  auto put_float = [&](int field, float value) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    if (bits == 0) return;
    put_varint((static_cast<std::uint64_t>(field) << 3) | kFixed32);
    for (int i = 0; i < 4; ++i) put_byte(static_cast<std::uint8_t>(bits >> (8 * i)));
  };

  if (sample.sensor != SensorType::kUnspecified) {
    put_varint((sample_fields::kSensor << 3) | kVarint);
    put_varint(static_cast<std::uint64_t>(sample.sensor));
  }
  if (sample.timestamp_ns != 0) {
    put_varint((sample_fields::kTimestampNs << 3) | kVarint);
    put_varint(static_cast<std::uint64_t>(sample.timestamp_ns));
  }
  put_float(sample_fields::kX, sample.x);
  put_float(sample_fields::kY, sample.y);
  put_float(sample_fields::kZ, sample.z);

  PutTag(session_fields::kSamples, kLengthDelimited, out);
  PutVarint(size, out);
  out->append(body, size);
}

std::string EncodeSession(const Session& session) {
  std::string out;
  out.reserve(256 + session.samples.size() * 30);
  EncodeLeadingFields(session, &out);
  for (const ImuSample& sample : session.samples) {
    AppendSampleRecord(sample, &out);
  }
  PutStringField(session_fields::kNotes, session.notes, &out);
  return out;
}

bool DecodeSession(std::string_view bytes, Session* session, std::string* error) {
  *session = Session();
  session->schema_version = 0;  // Absent unless the data has the field.
  std::string local_error;
  if (error == nullptr) error = &local_error;
  error->clear();

  Reader r(bytes);
  while (!r.done()) {
    int field = 0;
    WireType type = kVarint;
    if (!r.ReadTag(&field, &type)) break;
    std::uint64_t v = 0;
    std::string_view s;
    bool ok = true;
    if (field == session_fields::kSchemaVersion && type == kVarint) {
      ok = r.ReadVarint(&v);
      session->schema_version = static_cast<std::uint32_t>(v);
    } else if (field == session_fields::kSessionId && type == kLengthDelimited) {
      ok = r.ReadLengthDelimited(&s);
      session->session_id.assign(s.data(), s.size());
    } else if (field == session_fields::kStartUnixMs && type == kVarint) {
      ok = r.ReadVarint(&v);
      session->start_unix_ms = static_cast<std::int64_t>(v);
    } else if (field == session_fields::kDevice && type == kLengthDelimited) {
      ok = r.ReadLengthDelimited(&s);
      // Repeated occurrences of a message field merge, as in libprotobuf.
      if (ok && !DecodeDeviceInfo(s, &session->device, error)) return false;
    } else if (field == session_fields::kRequestedRateHz && type == kVarint) {
      ok = r.ReadVarint(&v);
      session->requested_rate_hz = static_cast<std::int32_t>(v);
    } else if (field == session_fields::kSamples && type == kLengthDelimited) {
      ok = r.ReadLengthDelimited(&s);
      if (ok) {
        ImuSample sample;
        if (!DecodeSample(s, &sample, error)) return false;
        session->samples.push_back(sample);
      }
    } else if (field == session_fields::kNotes && type == kLengthDelimited) {
      ok = r.ReadLengthDelimited(&s);
      session->notes.assign(s.data(), s.size());
    } else {
      ok = r.Skip(type);
    }
    if (!ok) break;
  }
  if (!r.error().empty()) {
    *error = "Session: " + r.error();
    return false;
  }
  if (session->schema_version == 0) {
    *error = "Session: schema_version is missing. This is not an imu-bench file.";
    return false;
  }
  if (session->schema_version > kSchemaVersion) {
    *error = "Session: schema_version " + std::to_string(session->schema_version) +
             " is newer than this build supports (" + std::to_string(kSchemaVersion) +
             "). Update imu-bench.";
    return false;
  }
  return true;
}

}  // namespace imu_core
