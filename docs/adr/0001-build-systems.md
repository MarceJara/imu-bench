# ADR 0001: Gradle + CMake for the app, CMake + Bazel for the desktop

| Item | Value |
|---|---|
| Status | Accepted |
| Date | 2026-12-13 |

## Context

The project plan specified Bazel for all parts. The plan also gave a
plan B for the risk "Bazel + NDK is complex": use Gradle for the app and
Bazel for the core and the CLI.

Facts:

1. Android Studio, the Android Gradle Plugin (AGP), lint and the APK
   packaging work with Gradle. AGP builds native code with CMake or
   ndk-build, not with Bazel.
2. Bazel Android rules (`rules_android`, `rules_android_ndk`) work, but
   they need more setup and change often. A reviewer cannot open the
   project in Android Studio with them.
3. The C++ core must build on desktops for the tests and the CLI.
4. Bazel is the build tool of many robotics teams. CMake is the most
   common C++ build tool.

## Decision

1. Gradle (AGP 8.10) builds the app. Its `externalNativeBuild` runs
   `app/src/main/cpp/CMakeLists.txt`, which adds `imu_core/` and
   `capture/` as subdirectories.
2. The desktop code has two equivalent builds:
   - CMake (`CMakeLists.txt`): the quick path for contributors.
   - Bazel with bzlmod (`MODULE.bazel`): it also builds the libprotobuf
     interop test.
3. Each module has one `CMakeLists.txt` and one `BUILD.bazel`. CI runs
   both builds.

## Consequences

Good:

- The app opens and builds in Android Studio with no extra step.
- The same C++ files build in the app and on the desktop.
- Bazel shows the module boundaries (visibility, explicit deps).

Bad:

- Two build descriptions to keep in sync for the desktop. Mitigation: CI
  fails if one of them does not build or test.
