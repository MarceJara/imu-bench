# imu-bench

[![ci](https://github.com/MarceJara/imu-bench/actions/workflows/ci.yml/badge.svg)](https://github.com/MarceJara/imu-bench/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

imu-bench measures the quality of the accelerometer and the gyroscope of
Android devices. An Android app reads the sensors from C++ (NDK) and
records sessions in protobuf format. A desktop tool calculates bias,
noise, timing jitter, Allan deviation and outliers.

## Features

| Area | What it does |
|---|---|
| Native capture | Reads `ASensorEventQueue` on its own `ALooper` thread. No JNI and no Java heap on the sensor path. |
| Lock-free hand-off | Single-producer single-consumer ring buffer (acquire/release, cache-line padding). The sensor thread never blocks. |
| Streaming file | Writes each sample to a protobuf file while it records. Constant memory for captures of 60 minutes or more. |
| Metrics | Bias and gravity error, Welford noise, jitter (mean, p50, p99, lost samples), overlapping Allan deviation (noise density, bias instability), outliers > 5σ. |
| Same analysis everywhere | `imu_core` runs in the app and in the CLI. It has no Android dependency. |
| Tests | 46 tests: synthetic signals with known noise, golden protobuf bytes, a two-thread stress test, CLI smoke tests. Plus a byte-for-byte interop test against libprotobuf (Bazel). |
| CI | CMake (Linux, Windows), Bazel, ASan/UBSan, TSan, clang-format, APK build and lint. |

## Quick start (no phone)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure

# Make a synthetic session and analyze it.
./build/tools/imu_analyze/imu_analyze generate demo.imupb --rate 400 --seconds 600
./build/tools/imu_analyze/imu_analyze analyze demo.imupb --allan-csv demo_allan.csv
```

On Windows with the Visual Studio generator, the CLI is in
`build/tools/imu_analyze/Release/`.

## Record on a device

```sh
./gradlew assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
adb shell am start -n io.github.marcejara.imubench/.MainActivity \
    --ez autostart true --ei rate_hz 400 --ei duration_s 3600
adb pull /sdcard/Android/data/io.github.marcejara.imubench/files/sessions ./sessions
imu_analyze analyze sessions/<id>.imupb
```

The full procedure is in [docs/capture-procedure.md](docs/capture-procedure.md).

## Example report (synthetic data, 10 min at 400 Hz)

```text
== gyroscope (rad/s) ==
Samples:   239761 over 600.0 s
Rate:      nominal 400.01 Hz, effective 399.60 Hz
Interval:  mean 2.5025 ms, p50 2.4999 ms, p99 2.6674 ms, max 5.205 ms, stddev 0.1060 ms
Lost:      239 samples (0.100 %), non-monotonic: 0

axis   mean (bias)       stddev           min           max outliers    noise density     bias instab.    at tau
x        +0.002114     0.003498     -0.013066     +0.016641        0        1.750e-04        6.094e-05    157.7s
y        -0.001352     0.003479     -0.017538     +0.013775        0        1.730e-04        8.684e-05     25.0s
z        +0.001585     0.003491     -0.013426     +0.016746        0        1.744e-04        1.106e-05    250.0s
ARW (deg/sqrt(h)):   x 0.6018  y 0.5948  z 0.5995
```

The true noise density of this synthetic gyroscope is 1.745e-4 rad/s/√Hz.
The analyzer error is less than 1 %.

## Results

Two phones at rest, 2026-12-13. Full analysis: [docs/results.md](docs/results.md).
Interactive report: https://claude.ai/artifact/4pQ3BHdYqcodfWFX4nnod5

| Device | IMU | Rate | Capture | Lost | Gyro ARW (deg/√h) | Gyro bias instability (deg/h) | Gravity error |
|---|---|---|---|---|---|---|---|
| Huawei Y9 2019 | ST LSM6DS3 | 251.86 Hz | 60 min | 0 | 0.17–0.24 | 8.8–27.4 | −0.41 % |
| Redmi Note 10S | TDK ICM-40607 | 201.09 Hz | 60 s | 0 | 0.13–0.21 | Not valid (60 s) | +1.97 % |

![Allan deviation of the two phones](docs/img/allan_devices.png)

Findings:

- The capture has no lost samples, and the timestamp jitter is less than 6 µs.
- The white noise of the two gyroscopes is typical for consumer MEMS.
- The Huawei gives the gyroscope without bias correction (−1072 deg/h on y),
  and its bias drifts after τ ≈ 5 s, likely because of temperature.
- The Redmi accelerometer has a gravity error of +1.97 % (calibration).
- The Meta Quest 3S gives its IMU only as a vendor sensor. Support is on the roadmap.

## Architecture

```mermaid
flowchart LR
  hal[Sensor HAL] --> st[Sensor thread<br/>ALooper + ASensorEventQueue]
  st -->|TryPush| rb[(SPSC ring buffer)]
  rb -->|TryPop| wt[Writer thread]
  wt --> file[(.imupb)]
  wt --> live[Live stats] --> ui[Java UI via JNI]
  file --> core[imu_core analyzer] --> rep[Text / JSON / Allan CSV]
  rep --> nb[Notebook: Allan plot]
```

Details: [docs/SDD.md](docs/SDD.md).

## Repository layout

| Path | Content |
|---|---|
| `imu_core/` | C++17 library: types, session codec, statistics, Allan deviation, analyzer, report. No Android code. |
| `capture/` | C++17: NDK sensor source, SPSC ring buffer, session recorder. |
| `app/` | Android app: Java UI, JNI bridge, Gradle module. |
| `proto/` | `imu_session.proto`: the file format. |
| `tools/imu_analyze/` | Desktop CLI. |
| `notebooks/` | Allan deviation plot (Jupyter). |
| `docs/` | Requirements, SDD, metrics, procedures, ADRs. |
| `cmake/` | Shared CMake settings. |
| `.github/workflows/` | CI. |

## Documentation

Start with [docs/README.md](docs/README.md). The documents follow
ASD-STE100 Simplified Technical English ([style guide](docs/style-guide.md)).

## Tech stack

C++17, Android NDK (`ASensorManager`, `ALooper`), Java + JNI, Protocol
Buffers, CMake, Bazel (bzlmod), Gradle, GoogleTest, GitHub Actions,
clang-format, clang-tidy, Python (pandas, matplotlib).

## Roadmap

| Version | Content |
|---|---|
| 0.1 | Capture, metrics, CLI, CI (this version) |
| 0.2 | Meta Quest IMU (vendor sensor 65537); temperature log |
| 0.3 | Camera–IMU time offset with Camera2 |
| Later | Optional sensor fusion |

## License

MIT. See [LICENSE](LICENSE).
