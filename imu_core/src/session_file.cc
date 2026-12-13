// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

#include "imu_core/session_file.h"

#include <cerrno>
#include <cstring>

#include "imu_core/session_codec.h"

namespace imu_core {
namespace {

std::string ErrnoMessage(const std::string& what, const std::string& path) {
  return what + " '" + path + "': " + std::strerror(errno);
}

}  // namespace

SessionFileWriter::~SessionFileWriter() {
  if (file_ != nullptr) Close();
}

bool SessionFileWriter::Open(const std::string& path, const Session& header, std::string* error) {
  if (file_ != nullptr) {
    *error = "SessionFileWriter is already open";
    return false;
  }
  file_ = std::fopen(path.c_str(), "wb");
  if (file_ == nullptr) {
    *error = ErrnoMessage("cannot create", path);
    return false;
  }
  buffer_.clear();
  buffer_.reserve(kBufferBytes + 64);
  samples_written_ = 0;
  bytes_written_ = 0;
  failed_ = false;
  EncodeSessionHeader(header, &buffer_);
  if (!Flush()) {
    *error = ErrnoMessage("cannot write", path);
    return false;
  }
  return true;
}

bool SessionFileWriter::Append(const ImuSample& sample) {
  if (file_ == nullptr) return false;
  AppendSampleRecord(sample, &buffer_);
  ++samples_written_;
  if (buffer_.size() >= kBufferBytes) return Flush();
  return !failed_;
}

bool SessionFileWriter::Flush() {
  if (file_ == nullptr) return false;
  if (!buffer_.empty()) {
    const std::size_t written = std::fwrite(buffer_.data(), 1, buffer_.size(), file_);
    if (written != buffer_.size()) failed_ = true;
    bytes_written_ += written;
    buffer_.clear();
  }
  return !failed_;
}

bool SessionFileWriter::Close() {
  if (file_ == nullptr) return false;
  Flush();
  if (std::fflush(file_) != 0) failed_ = true;
  if (std::fclose(file_) != 0) failed_ = true;
  file_ = nullptr;
  return !failed_;
}

bool WriteSessionFile(const std::string& path, const Session& session, std::string* error) {
  const std::string bytes = EncodeSession(session);
  std::FILE* file = std::fopen(path.c_str(), "wb");
  if (file == nullptr) {
    *error = ErrnoMessage("cannot create", path);
    return false;
  }
  const std::size_t written = std::fwrite(bytes.data(), 1, bytes.size(), file);
  const bool closed = std::fclose(file) == 0;
  if (written != bytes.size() || !closed) {
    *error = ErrnoMessage("cannot write", path);
    return false;
  }
  return true;
}

bool ReadSessionFile(const std::string& path, Session* session, std::string* error) {
  std::FILE* file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) {
    *error = ErrnoMessage("cannot open", path);
    return false;
  }
  std::string bytes;
  char chunk[64 * 1024];
  std::size_t count = 0;
  while ((count = std::fread(chunk, 1, sizeof(chunk), file)) > 0) {
    bytes.append(chunk, count);
  }
  const bool read_error = std::ferror(file) != 0;
  std::fclose(file);
  if (read_error) {
    *error = ErrnoMessage("cannot read", path);
    return false;
  }
  return DecodeSession(bytes, session, error);
}

}  // namespace imu_core
