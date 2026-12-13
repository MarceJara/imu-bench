// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

plugins {
  id("com.android.application")
}

android {
  namespace = "io.github.marcejara.imubench"
  compileSdk = 35
  ndkVersion = "29.0.14206865"

  defaultConfig {
    applicationId = "io.github.marcejara.imubench"
    // API 26: ASensorManager_getInstanceForPackage and
    // ASensorEventQueue_registerSensor.
    minSdk = 26
    targetSdk = 35
    versionCode = 1
    versionName = "0.1.0"

    ndk {
      abiFilters += listOf("arm64-v8a", "armeabi-v7a", "x86_64")
    }
    externalNativeBuild {
      cmake {
        arguments += listOf("-DANDROID_STL=c++_static")
      }
    }
  }

  externalNativeBuild {
    cmake {
      path = file("src/main/cpp/CMakeLists.txt")
      version = "3.22.1"
    }
  }

  buildTypes {
    release {
      isMinifyEnabled = false
      // No release keystore in the repository. Sign release builds with
      // your own key, or install the debug build.
    }
  }

  compileOptions {
    sourceCompatibility = JavaVersion.VERSION_17
    targetCompatibility = JavaVersion.VERSION_17
  }

  lint {
    abortOnError = true
    warningsAsErrors = false
  }
}
