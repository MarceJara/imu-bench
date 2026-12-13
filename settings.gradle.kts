// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Gradle builds only the Android app (module :app). The desktop C++ code
// builds with CMake or Bazel. See docs/build.md.

pluginManagement {
  repositories {
    google()
    mavenCentral()
    gradlePluginPortal()
  }
}

dependencyResolutionManagement {
  repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
  repositories {
    google()
    mavenCentral()
  }
}

rootProject.name = "imu-bench"

include(":app")
