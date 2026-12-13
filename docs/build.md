# Build and test

This document gives the procedures to build the desktop code, run the
tests, build the Android app and use the CLI.

## 1. Requirements

| Part | Tools |
|---|---|
| Desktop (CMake) | CMake 3.16 or later. A C++17 compiler: GCC 9+, Clang 10+ or MSVC 2019+. Internet access for the first configure (GoogleTest). |
| Desktop (Bazel) | Bazelisk. It downloads Bazel 7.4.1 (`.bazelversion`). |
| Android | JDK 17 or later, Android SDK (API 35), NDK 29.0.14206865, CMake 3.22.1. Gradle installs the NDK and CMake if they are missing and the SDK licenses are accepted. |
| Notebook | Python 3.10 or later, `notebooks/requirements.txt` |

## 2. Desktop build with CMake

1. Configure the build:

   ```sh
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
   ```

2. Build all targets:

   ```sh
   cmake --build build --config Release --parallel
   ```

3. Run the tests:

   ```sh
   ctest --test-dir build -C Release --output-on-failure
   ```

The result must be `100% tests passed`.

CMake options:

| Option | Default | Effect |
|---|---|---|
| `IMU_BENCH_BUILD_TESTS` | ON | Build the tests. Downloads GoogleTest 1.15.2. |
| `IMU_BENCH_WARNINGS_AS_ERRORS` | OFF | Stop the build on a compiler warning. CI sets it ON. |
| `IMU_BENCH_SANITIZE` | OFF | AddressSanitizer and UBSan (GCC, Clang). |
| `IMU_BENCH_TSAN` | OFF | ThreadSanitizer (GCC, Clang). |

To run the concurrency tests under ThreadSanitizer (Linux or macOS):

```sh
cmake -S . -B build-tsan -DCMAKE_CXX_COMPILER=clang++ -DIMU_BENCH_TSAN=ON
cmake --build build-tsan --parallel
ctest --test-dir build-tsan -R "SpscRingBuffer|SessionRecorder" --output-on-failure
```

## 3. Desktop build with Bazel

1. Run all tests, including the libprotobuf interop test:

   ```sh
   bazel test //...
   ```

2. Build the CLI:

   ```sh
   bazel build //tools/imu_analyze
   ```

NOTE: The first build compiles protobuf. This takes several minutes.

On Windows, use a short output root to prevent long path errors:

```sh
bazel --output_user_root=C:/bzl test //...
```

## 4. Use the CLI

| Command | Result |
|---|---|
| `imu_analyze analyze s.imupb` | Text report |
| `imu_analyze analyze s.imupb --json` | JSON report |
| `imu_analyze analyze s.imupb --allan-csv s_allan.csv` | Report and Allan curves in CSV |
| `imu_analyze analyze s.imupb --no-allan` | Report without Allan (fast) |
| `imu_analyze analyze s.imupb --outlier-sigma 4` | Outlier limit of 4σ |
| `imu_analyze generate demo.imupb --rate 400 --seconds 600` | Synthetic session |
| `imu_analyze dump s.imupb --limit 100` | First 100 samples as CSV |

Exit status: 0 = success, 1 = data or file error, 2 = usage error.

Make a demo without a phone:

```sh
imu_analyze generate demo.imupb --rate 400 --seconds 600
imu_analyze analyze demo.imupb --allan-csv demo_allan.csv
```

## 5. Android app

1. Set `ANDROID_HOME` to the Android SDK folder, or write
   `sdk.dir=<path>` in `local.properties`.
2. Build the debug APK:

   ```sh
   ./gradlew assembleDebug
   ```

3. Connect the device with USB debugging on.
4. Install the APK:

   ```sh
   adb install -r app/build/outputs/apk/debug/app-debug.apk
   ```

The APK is in `app/build/outputs/apk/debug/`. It contains the native
library for `arm64-v8a`, `armeabi-v7a` and `x86_64`.

To record sessions, follow `capture-procedure.md`.

## 6. Notebook

1. Install the Python packages:

   ```sh
   python -m pip install -r notebooks/requirements.txt
   ```

2. Make the CSV with `imu_analyze analyze ... --allan-csv`.
3. Start Jupyter:

   ```sh
   jupyter lab notebooks/allan_deviation.ipynb
   ```

4. Set `CSV_FILES` in the second cell.
5. Run all cells. The notebook writes `allan_deviation.png`.

## 7. Format and static analysis

Format all C++ files:

```sh
git ls-files '*.cc' '*.h' | xargs clang-format -i
```

Run clang-tidy on one file (after a CMake configure):

```sh
clang-tidy -p build imu_core/src/allan.cc
```

## 8. Continuous integration

`.github/workflows/ci.yml` runs these jobs on each push and pull request:

| Job | Check |
|---|---|
| `cmake (ubuntu-24.04)`, `cmake (windows-2022)` | Build with warnings as errors, all CTest tests |
| `sanitizers (asan+ubsan)`, `sanitizers (tsan)` | All tests under the sanitizers (Clang) |
| `bazel` | `bazel test //...` with the protobuf interop test |
| `format` | `clang-format --dry-run --Werror` |
| `android` | `assembleDebug`, `lintDebug`, APK as artifact |
