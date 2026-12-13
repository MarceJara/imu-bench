# Changelog

All notable changes are in this file. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/). The project uses
[Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- Device results in `docs/results.md` (pending captures).

## [0.1.0] - 2026-12-13

### Added

- `imu_core`: types, Welford statistics, jitter, overlapping Allan
  deviation, outliers, analyzer with warnings, text/JSON/CSV reports,
  synthetic session generator.
- Protobuf session format (`proto/imu_session.proto`, schema version 1)
  and a dependency-free streaming codec.
- `capture`: NDK sensor source on a dedicated `ALooper` thread, lock-free
  SPSC ring buffer, session recorder with a writer thread.
- Android app (Java + JNI) with live statistics and adb automation
  (`--ez autostart true`).
- `imu_analyze` CLI: `analyze`, `generate`, `dump`.
- Allan deviation notebook.
- CMake and Bazel builds, 46 CTest tests plus the libprotobuf interop
  test, GitHub Actions CI.
- Documentation: requirements, SDD, metrics, session format, build,
  capture procedure, ADRs, style guide (ASD-STE100).
