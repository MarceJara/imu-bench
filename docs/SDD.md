# Software Design Description (SDD)

| Item | Value |
|---|---|
| Project | imu-bench |
| Version | 0.1.0 |
| Status | Implemented. Device results are pending. |
| Structure | IEEE Std 1016-2009 (design viewpoints) |
| Language | ASD-STE100 (see `style-guide.md`) |

## 1. Introduction

### 1.1 Purpose

This document describes the design of imu-bench. It is for developers who
change the code, and for reviewers who check the design decisions.

### 1.2 Scope

imu-bench is an open source Android app and a desktop tool. The app reads
the accelerometer and the gyroscope from C++ (NDK) and records sessions
in protobuf format. The desktop tool measures the sensor quality: bias,
noise, timing jitter, Allan deviation and outliers.

### 1.3 Definitions

| Term | Definition |
|---|---|
| Allan deviation (ADEV) | σ(τ): a measure of signal stability as a function of the averaging time τ. |
| Bias | The mean output of a sensor at rest, minus the true value. |
| Bias instability | The flat minimum of the ADEV curve divided by 0.664. |
| Jitter | The variation of the time between two consecutive samples. |
| Noise density | White noise level in units/√Hz. ADEV of white noise at τ = 1 s. |
| SPSC | Single producer, single consumer. |
| HAL | Hardware Abstraction Layer: the vendor code under the Android sensor service. |

The other terms are in `style-guide.md`, section "Fixed terms".

### 1.4 References

1. IEEE Std 952-1997, *Specification Format Guide and Test Procedure for
   Single-Axis Interferometric Fiber Optic Gyros*, annex C (Allan
   variance).
2. IEEE Std 1554-2005, *Recommended Practice for Inertial Sensor Test
   Equipment, Instrumentation, Data Acquisition, and Analysis*.
3. B. P. Welford, "Note on a method for calculating corrected sums of
   squares and products", *Technometrics*, 1962.
4. Android NDK reference: `sensor.h`, `looper.h`.
5. Protocol Buffers encoding: <https://protobuf.dev/programming-guides/encoding/>.
6. `requirements.md`: the requirements that this design satisfies.

## 2. Stakeholders and concerns

| Stakeholder | Concern | Where the design answers it |
|---|---|---|
| Developer of XR or robotics software | How good is the IMU of this device? | Section 5.4, `metrics.md` |
| Reviewer of this portfolio | Is the native code correct under concurrency? | Sections 6, 7 |
| Contributor | Can I build and test without a phone? | Section 8, `build.md` |
| Data user | Can other tools read the files? | Section 5.3, `session-format.md` |

## 3. Context viewpoint

```mermaid
flowchart LR
  user([Operator]) -->|"rate, duration, Start"| app
  adb([adb / script]) -->|"am start --ez autostart true"| app
  subgraph device [Android device]
    hal[Sensor HAL] -->|events| svc[Android sensor service]
    svc -->|ASensorEventQueue| app[imu-bench app]
    app -->|".imupb, .report.txt, .report.json"| storage[(App storage)]
  end
  storage -->|adb pull| cli[imu_analyze CLI]
  cli -->|"report, JSON, Allan CSV"| nb[Jupyter notebook]
  nb --> png[[Allan plot]]
```

The app is the only part that runs on the device. The analysis code
(`imu_core`) runs both in the app and in the CLI. Both give the same
report.

## 4. Composition viewpoint

### 4.1 Modules

| Module | Path | Language | Depends on | Responsibility |
|---|---|---|---|---|
| imu_core | `imu_core/` | C++17 | Standard library only | Types, session codec and files, statistics, Allan deviation, analyzer, report format, synthetic data. |
| capture | `capture/` | C++17 | imu_core; NDK on Android | Sensor thread (`AndroidImuSource`), ring buffer, writer thread (`SessionRecorder`). |
| app | `app/` | Java 17, C++17 | capture, imu_core | UI, intents, JNI bridge. |
| proto | `proto/` | Protobuf | None | Schema of record for the file format. |
| imu_analyze | `tools/imu_analyze/` | C++17 | imu_core | CLI: analyze, generate, dump. |
| notebooks | `notebooks/` | Python | pandas, matplotlib | Allan plot. |

### 4.2 Dependency rules

1. `imu_core` must not include any Android, JNI or third-party header.
2. Only `capture/src/android_imu_source.cc` and `app/src/main/cpp/` may
   include NDK headers.
3. No module may depend on `app`.

These rules keep `imu_core` testable on any desktop (REQ-QA-001).

```mermaid
flowchart TD
  app[app: Java UI + JNI] --> capture
  capture --> imu_core
  cli[tools/imu_analyze] --> imu_core
  interop[protobuf_interop_test] --> imu_core
  interop --> proto[proto: cc_proto_library]
```

## 5. Logical and information viewpoints

### 5.1 Main types (`imu_core/types.h`)

| Type | Fields | Note |
|---|---|---|
| `ImuSample` | sensor, timestamp_ns, x, y, z | 32 bytes in memory. Trivially copyable, so it can go in the ring buffer. |
| `SensorInfo` | type, name, vendor, resolution, max_range, min_delay_us, fifo_max_event_count | The NDK has no getter for max_range. Java gives it. |
| `DeviceInfo` | manufacturer, model, os_version, sdk_int, sensors | |
| `Session` | schema_version, session_id, start_unix_ms, device, requested_rate_hz, notes, samples | `samples` has the events of all sensors in arrival order. |

### 5.2 Analysis pipeline (`imu_core/analyzer.cc`)

```mermaid
flowchart LR
  s[Session] --> split[Split by sensor]
  split --> ts[Timestamps] --> jit[ComputeJitter]
  split --> ax[Axis values x, y, z]
  ax --> w[RunningStats: mean, stddev]
  w --> out[FindOutliers > 5σ]
  ax --> adev[OverlappingAllanDeviation, tau0 = p50 interval]
  adev --> sum[SummarizeAllan]
  jit --> rep[SensorReport]
  w --> rep
  out --> rep
  sum --> rep
  rep --> warn[Warnings] --> sr[SessionReport]
```

The analyzer uses the median interval (p50) as τ₀ for the Allan
deviation. The median ignores gaps, so a few lost samples do not change
τ₀. The Allan calculation assumes uniform sampling. Lost samples make the
curve slightly wrong at short τ. The report shows the lost sample count,
so the reader can judge this.

The formulas are in `metrics.md`.

### 5.3 File format (`proto/imu_session.proto`)

A session file is one protobuf `Session` message. Section
`session-format.md` gives the full schema and the compatibility rules.

Key design point: protobuf merges repeated fields that appear more than
once. The recorder therefore writes the header fields first, and then
appends one `samples` field (about 26 bytes) per event. The file is valid
after each buffer flush. A 60-minute capture at 400 Hz with two
sensors is about 75 MB, and the app never holds it in memory
(REQ-CAP-004, REQ-FMT-002).

### 5.4 Report

The report has three forms from one `SessionReport`:

| Form | Function | Use |
|---|---|---|
| Text | `FormatReportText` | Terminal, app screen, `.report.txt` |
| JSON | `FormatReportJson` | Scripts, `.report.json` |
| CSV | `FormatAllanCsv` | Notebook (Allan curves) |

## 6. Concurrency viewpoint

### 6.1 Threads

| Thread | Owner | Work | Forbidden work |
|---|---|---|---|
| Java main (UI) | Android | Buttons, status poll every 500 ms | Long analysis |
| Sensor thread | `AndroidImuSource` | `ALooper_pollOnce`, `ASensorEventQueue_getEvents`, `Push()` | Locks, allocation, I/O, JNI |
| Writer thread | `SessionRecorder` | `TryPop()`, file write, live statistics | None (it may block on I/O) |
| Analysis thread | `MainActivity` | `nativeAnalyze()` after a capture | UI calls |

### 6.2 Hand-off between threads

```mermaid
sequenceDiagram
  participant HAL as Sensor service
  participant ST as Sensor thread
  participant RB as SpscRingBuffer (65536 slots)
  participant WT as Writer thread
  participant F as .imupb file
  participant UI as Java UI
  HAL->>ST: events (ALooper wakes up)
  loop each event
    ST->>RB: TryPush(sample) [release store of head]
  end
  loop every 2 ms or when data is present
    WT->>RB: TryPop() [acquire load of head]
    WT->>F: Append (64 KiB buffer)
    WT->>WT: update RunningStats, every 256 samples publish snapshot
  end
  UI->>WT: Snapshot() [mutex, not on the sensor path]
```

Design rules:

1. `SpscRingBuffer` uses acquire/release atomics only. The producer and
   the consumer indexes are on separate 64-byte cache lines, so the
   threads do not invalidate each other's lines (false sharing).
2. Each side keeps a cached copy of the other side's index. It reloads
   the atomic only when the cached value shows "full" or "empty". This
   halves the cross-core traffic in the normal case.
3. If the ring buffer is full, `Push()` drops the sample and increments
   `overflow`. The sensor thread never waits. The report shows overflow
   (REQ-CAP-006).
4. The mutex protects only the snapshot between the writer thread and the
   UI. The sensor thread never touches it.
5. Stop order: stop the sensor thread first, then the recorder. The
   writer thread then drains all queued samples before it closes the
   file.

### 6.3 Verification of the concurrency

| Check | How |
|---|---|
| No loss, no reorder | `spsc_ring_buffer_test`: 2 000 000 items between two threads. |
| No data race | The same test under ThreadSanitizer in CI (`IMU_BENCH_TSAN`). |
| End to end | `session_recorder_test`: a producer thread pushes a synthetic session. The file must be equal to the input. |

## 7. Interface viewpoint

### 7.1 JNI (`NativeBridge.java` ↔ `jni_bridge.cc`)

| Java method | Returns | Thread |
|---|---|---|
| `nativeListSensors(packageName)` | Text | UI |
| `nativeStart(package, path, rateHz, device fields, sessionId, startUnixMs, maxRanges, notes)` | `null` or error text | UI |
| `nativeLiveStatus()` | Text | UI |
| `nativeStop()` | Summary text; starts with `ERROR` on failure | UI |
| `nativeAnalyze(path, json)` | Report text or JSON | Analysis thread |

The JNI interface passes only strings and numbers. It does not pass a
sample, so no sensor event goes through the Java heap. A global mutex in
`jni_bridge.cc` serializes start, stop and status.

### 7.2 Intent interface (automation)

| Extra | Type | Default | Meaning |
|---|---|---|---|
| `autostart` | boolean | false | Start a capture at once. |
| `rate_hz` | int | 200 | Requested rate. 0 = fastest. |
| `duration_s` | int | 60 | Stop after this time. 0 = stop by hand. |
| `notes` | string | "" | Text stored in the session. |

When the analysis ends, the app writes the log line
`CAPTURE_DONE path=<file>` with the tag `imu-bench`.

### 7.3 CLI

See `build.md`, section 4, and `imu_analyze --help`.

## 8. Deployment and build viewpoint

| Build | Tool | Targets | Platforms |
|---|---|---|---|
| Desktop | CMake ≥ 3.16 | imu_core, capture (portable), imu_analyze, tests | Linux, Windows, macOS |
| Desktop | Bazel 7 (bzlmod) | Same, plus the libprotobuf interop test | Linux, Windows, macOS |
| Android | Gradle 8.14 + AGP 8.10 + CMake 3.22 + NDK 29 | APK for arm64-v8a, armeabi-v7a, x86_64 | Android 8.0 (API 26) and later |

The decision for two build systems is in `adr/0001-build-systems.md`.

## 9. Traceability

| Requirement | Design element | Test or check |
|---|---|---|
| REQ-CAP-001, 002 | `AndroidImuSource` | Inspection; device demonstration |
| REQ-CAP-003 | `SpscRingBuffer` | `spsc_ring_buffer_test` (+ TSan) |
| REQ-CAP-004 | `SessionRecorder`, `SessionFileWriter` | `session_recorder_test`, `SessionFileTest` |
| REQ-CAP-005, 006 | `LiveSnapshot`, `overflow_` | `session_recorder_test` |
| REQ-CAP-007, 009 | `MainActivity` | Device demonstration |
| REQ-CAP-008 | `AndroidManifest.xml` | Inspection |
| REQ-CAP-010 | `QuerySensors`, `DeviceInfo` | `session_codec_test` (round trip) |
| REQ-MET-001 | `AnalyzeSensor` (mean, gravity_error) | `analyzer_test` |
| REQ-MET-002 | `RunningStats` | `running_stats_test` |
| REQ-MET-003 | `ComputeJitter` | `jitter_test` |
| REQ-MET-004 | `OverlappingAllanDeviation`, `SummarizeAllan` | `allan_test`, `analyzer_test` |
| REQ-MET-005 | `FindOutliers` | `outliers_test`, `analyzer_test` |
| REQ-MET-006 | `AddWarnings` | `analyzer_test` |
| REQ-FMT-001 | `session_codec.cc` | `session_codec_test` (golden bytes), `protobuf_interop_test` (same bytes as libprotobuf) |
| REQ-FMT-002 | `EncodeSessionHeader`, `AppendSampleRecord` | `StreamingHeaderPlusRecordsEqualsFullSession` |
| REQ-FMT-003, 004 | `DecodeSession` | `RejectsMissingAndNewerSchemaVersion`, `SkipsUnknownFields` |
| REQ-CLI-001…004 | `tools/imu_analyze/main.cc` | CTest `cli_*` |
| REQ-QA-001…003 | CMake, Bazel, `.github/workflows/ci.yml` | CI |

## 10. Design rationale

| Decision | Record |
|---|---|
| Gradle + CMake for the app, CMake + Bazel for the desktop | `adr/0001-build-systems.md` |
| Own protobuf wire codec, verified against libprotobuf | `adr/0002-own-protobuf-wire-codec.md` |
| Native sensor thread and lock-free SPSC ring buffer | `adr/0003-native-sensor-thread.md` |
| Row-oriented, append-only session format | `adr/0004-streaming-session-format.md` |

## 11. Risks and limits

| Risk or limit | Effect | Mitigation |
|---|---|---|
| Android 12+ limits rates to 200 Hz without permission | No high-rate data | `HIGH_SAMPLING_RATE_SENSORS` in the manifest |
| Some devices stop sensor events when the screen is off | Gaps in long captures | `FLAG_KEEP_SCREEN_ON` during a capture; lost samples in the report |
| A VR headset can hide the raw IMU from apps, or stop it when nobody wears it | No data or short data | The app lists the sensors that it sees, and the report documents what the device gives |
| Allan deviation needs 30 to 60 min at rest | Short captures give no bias instability | Warning in the report; `minimum_at_end` flag |
| Lost samples break the uniform-sampling assumption | Small error at short τ | Lost samples in the report; τ₀ from the median |
| The vendor HAL can filter the signal (low-pass) | Curve below the -1/2 line at short τ | Noise density from a slope fit, not from the first point |
