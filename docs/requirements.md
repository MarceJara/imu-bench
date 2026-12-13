# Software requirements

This document gives the requirements of imu-bench v0.1. Each requirement
has an identifier, a priority and a verification method. The SDD
(`SDD.md`, section 9) traces each requirement to the design and to the
tests.

Priority: **M** = must (v0.1), **S** = should (v0.1 if possible),
**L** = later (v0.2 or after).
Verification: **T** = automatic test, **I** = inspection, **D** =
demonstration on a device.

## 1. Purpose and scope

imu-bench measures the quality of the accelerometer and the gyroscope of
Android devices. The device records a session at rest. The analyzer then
calculates bias, noise, timing jitter, Allan deviation and outliers.

Out of scope for v0.1: camera-IMU time offset (v0.2), sensor fusion,
magnetometer, iOS.

## 2. Capture requirements

| ID | Requirement | Priority | Verification |
|---|---|---|---|
| REQ-CAP-001 | The app shall read the accelerometer and the gyroscope through the NDK sensor API (`ASensorManager`, `ASensorEventQueue`, `ALooper`). | M | I |
| REQ-CAP-002 | The app shall read the sensor events on a native thread that the app owns, not on the Java main thread. | M | I |
| REQ-CAP-003 | The sensor thread shall send samples to the writer thread through a lock-free single-producer single-consumer ring buffer. | M | T |
| REQ-CAP-004 | The writer thread shall write each sample to the session file while the capture runs (streaming), without the full session in memory. | M | T |
| REQ-CAP-005 | The app shall show live statistics (count, rate, mean, standard deviation per axis) at least every 1 s. | M | T, D |
| REQ-CAP-006 | The app shall count the samples that do not fit in the ring buffer and show the count. | M | T |
| REQ-CAP-007 | The user shall select the requested rate: 100 Hz, 200 Hz, 400 Hz or fastest. | M | D |
| REQ-CAP-008 | The app shall declare `HIGH_SAMPLING_RATE_SENSORS`, so rates above 200 Hz are possible on Android 12+. | M | I |
| REQ-CAP-009 | A capture shall start from adb without screen input (`--ez autostart true`), for devices such as a VR headset. | S | D |
| REQ-CAP-010 | The app shall record the device identity and the sensor properties (name, vendor, resolution, range, minimum delay, FIFO size). | M | T, D |

## 3. Metric requirements

| ID | Requirement | Priority | Verification |
|---|---|---|---|
| REQ-MET-001 | The analyzer shall report the bias of each axis (mean). For the accelerometer, it shall also report the gravity error: norm of the mean vector minus 9.80665 m/s². | M | T |
| REQ-MET-002 | The analyzer shall report the noise of each axis (sample standard deviation) with the Welford algorithm. | M | T |
| REQ-MET-003 | The analyzer shall report the sample interval statistics for each sensor: mean, standard deviation, p50, p99, minimum, maximum, nominal and effective rate, lost samples and non-monotonic timestamps. | M | T |
| REQ-MET-004 | The analyzer shall calculate the overlapping Allan deviation of each axis, and report the noise density (slope -1/2 fit at τ = 1 s) and the bias instability (minimum / 0.664). | M | T |
| REQ-MET-005 | The analyzer shall count the samples farther than 5σ from the mean, and list the first indices. It shall not remove them. | M | T |
| REQ-MET-006 | The analyzer shall write a warning when the data cannot give a correct result (short capture, movement, gaps, outliers, no Allan minimum). | M | T |

## 4. Format requirements

| ID | Requirement | Priority | Verification |
|---|---|---|---|
| REQ-FMT-001 | A session file shall be one `imu_bench.v1.Session` protobuf message (`proto/imu_session.proto`), readable by libprotobuf and `protoc --decode`. | M | T |
| REQ-FMT-002 | The format shall permit append-only writes: header fields first, then one `samples` field per event. | M | T |
| REQ-FMT-003 | Each file shall contain `schema_version`. A reader shall reject a file with a higher version than it supports. | M | T |
| REQ-FMT-004 | A reader shall skip unknown fields. | M | T |

## 5. Tool requirements

| ID | Requirement | Priority | Verification |
|---|---|---|---|
| REQ-CLI-001 | `imu_analyze analyze` shall print the report as text or JSON, and write the Allan curves as CSV on request. | M | T |
| REQ-CLI-002 | `imu_analyze generate` shall write a synthetic session with known noise parameters. | M | T |
| REQ-CLI-003 | `imu_analyze dump` shall print the samples as CSV. | S | T |
| REQ-CLI-004 | The CLI shall return 0 on success, 1 on a data or file error, and 2 on a usage error. | M | T |
| REQ-NB-001 | A notebook shall plot the Allan curves from the CSV on log-log axes. | S | I |

## 6. Quality requirements

| ID | Requirement | Priority | Verification |
|---|---|---|---|
| REQ-QA-001 | `imu_core` shall have no Android dependency and shall build on Linux, Windows and macOS. | M | T (CI) |
| REQ-QA-002 | Unit tests shall verify the metrics against synthetic signals with known parameters. | M | T |
| REQ-QA-003 | CI shall build and test with CMake (Linux, Windows) and Bazel (Linux), run AddressSanitizer, UBSan and ThreadSanitizer, check the format and build the APK. | M | I (CI) |
| REQ-QA-004 | Code, comments and documentation shall be in English. Documents shall follow `style-guide.md`. | M | I |
| REQ-QA-005 | The project shall have the MIT license. | M | I |

## 7. Later requirements

| ID | Requirement | Priority |
|---|---|---|
| REQ-V2-001 | Measure the time offset between the camera (Camera2) and the IMU. | L |
| REQ-V2-002 | Optional sensor fusion (orientation) for a moving capture. | L |
| REQ-V2-003 | Temperature data, if the device gives it. | L |
