// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Encoder and decoder for the protobuf wire format of the Session message
// in proto/imu_session.proto.
//
// Why a small codec and not libprotobuf: the capture code runs on four
// Android ABIs, and libprotobuf adds a large build and binary cost for a
// schema with five messages. This codec writes the same bytes as
// libprotobuf (see protobuf_interop_test.cc), so protoc, Python and any
// other protobuf tool can read the files.
//
// The encoder supports streaming. A protobuf message is a list of fields,
// and the parser merges fields that appear more than once. A recorder can
// therefore write the header fields first and then append one `samples`
// field per event, without the full session in memory.

#ifndef IMU_CORE_SESSION_CODEC_H_
#define IMU_CORE_SESSION_CODEC_H_

#include <string>
#include <string_view>

#include "imu_core/types.h"

namespace imu_core {

// Field numbers of the Session message. They must match the .proto file.
namespace session_fields {
inline constexpr int kSchemaVersion = 1;
inline constexpr int kSessionId = 2;
inline constexpr int kStartUnixMs = 3;
inline constexpr int kDevice = 4;
inline constexpr int kRequestedRateHz = 5;
inline constexpr int kSamples = 6;
inline constexpr int kNotes = 7;
}  // namespace session_fields

// Appends all fields of the session except `samples` to out.
void EncodeSessionHeader(const Session& session, std::string* out);

// Appends one `samples` field (tag, length and ImuSample body) to out.
// Bytes from EncodeSessionHeader followed by any number of these records
// form a valid Session message.
void AppendSampleRecord(const ImuSample& sample, std::string* out);

// Returns the full encoding of the session.
std::string EncodeSession(const Session& session);

// Parses a Session message. Unknown fields are skipped, so a file from a
// newer minor version is still readable. Returns false and sets error if
// the data is not a valid message, or if schema_version is higher than
// kSchemaVersion.
bool DecodeSession(std::string_view bytes, Session* session, std::string* error);

}  // namespace imu_core

#endif  // IMU_CORE_SESSION_CODEC_H_
