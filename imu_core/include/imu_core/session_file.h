// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Read and write session files (.imupb). A session file holds exactly one
// encoded Session message, with no extra header. To inspect a file:
//
//   protoc --decode=imu_bench.v1.Session proto/imu_session.proto < x.imupb

#ifndef IMU_CORE_SESSION_FILE_H_
#define IMU_CORE_SESSION_FILE_H_

#include <cstdint>
#include <cstdio>
#include <string>

#include "imu_core/types.h"

namespace imu_core {

// Writes a session file incrementally. Not thread-safe: use one thread.
class SessionFileWriter {
 public:
  SessionFileWriter() = default;
  ~SessionFileWriter();

  SessionFileWriter(const SessionFileWriter&) = delete;
  SessionFileWriter& operator=(const SessionFileWriter&) = delete;

  // Creates the file and writes the header fields of `header`. The
  // samples of `header` are ignored. Returns false and sets error if the
  // file cannot be created.
  bool Open(const std::string& path, const Session& header, std::string* error);

  // Buffers one sample. Writes the buffer to the file when it is full.
  // Returns false if a write failed.
  bool Append(const ImuSample& sample);

  // Writes the buffer and closes the file. Returns false if a write
  // failed at any time since Open.
  bool Close();

  bool is_open() const { return file_ != nullptr; }
  std::uint64_t samples_written() const { return samples_written_; }
  std::uint64_t bytes_written() const { return bytes_written_; }

 private:
  bool Flush();

  static constexpr std::size_t kBufferBytes = 64 * 1024;

  std::FILE* file_ = nullptr;
  std::string buffer_;
  std::uint64_t samples_written_ = 0;
  std::uint64_t bytes_written_ = 0;
  bool failed_ = false;
};

// Writes a complete session to a file.
bool WriteSessionFile(const std::string& path, const Session& session, std::string* error);

// Reads and decodes a session file.
bool ReadSessionFile(const std::string& path, Session* session, std::string* error);

}  // namespace imu_core

#endif  // IMU_CORE_SESSION_FILE_H_
