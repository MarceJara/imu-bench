# Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
#
# Desktop build: imu_core, the portable part of capture, the imu_analyze CLI
# and the unit tests. The Android app has its own CMake entry point in
# app/src/main/cpp/CMakeLists.txt, which reuses imu_core/ and capture/.
#
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build --config Release
#   ctest --test-dir build -C Release --output-on-failure

cmake_minimum_required(VERSION 3.16)
project(imu_bench VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(IMU_BENCH_BUILD_TESTS "Build the unit tests (downloads GoogleTest)" ON)
option(IMU_BENCH_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(IMU_BENCH_SANITIZE "Build with AddressSanitizer and UBSan (GCC/Clang)" OFF)
option(IMU_BENCH_TSAN "Build with ThreadSanitizer (GCC/Clang)" OFF)

include(cmake/compiler_options.cmake)

if(IMU_BENCH_BUILD_TESTS)
  include(FetchContent)
  FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
    URL_HASH SHA256=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  # Use the same C runtime as the project on Windows.
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
  enable_testing()
  include(GoogleTest)
endif()

add_subdirectory(imu_core)
add_subdirectory(capture)
add_subdirectory(tools/imu_analyze)
