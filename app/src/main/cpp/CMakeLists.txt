# Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
#
# Native part of the Android app. Gradle (externalNativeBuild) runs this
# file once per ABI with the NDK toolchain. It reuses the same imu_core and
# capture sources as the desktop build.

cmake_minimum_required(VERSION 3.22.1)
project(imubench_jni LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(IMU_BENCH_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
set(IMU_BENCH_BUILD_TESTS OFF)
include(${IMU_BENCH_ROOT}/cmake/compiler_options.cmake)

add_subdirectory(${IMU_BENCH_ROOT}/imu_core ${CMAKE_CURRENT_BINARY_DIR}/imu_core)
add_subdirectory(${IMU_BENCH_ROOT}/capture ${CMAKE_CURRENT_BINARY_DIR}/capture)

add_library(imubench_jni SHARED jni_bridge.cc)
target_link_libraries(imubench_jni PRIVATE capture imu_core android log)
imu_bench_set_warnings(imubench_jni)
# Support 16 KB memory pages (required for new apps on Android 15+).
target_link_options(imubench_jni PRIVATE "-Wl,-z,max-page-size=16384")
