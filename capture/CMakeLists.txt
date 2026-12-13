# Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
#
# capture: sensor thread, lock-free ring buffer and session recorder.
# android_imu_source.cc is compiled only for Android.

find_package(Threads REQUIRED)

set(CAPTURE_SOURCES src/session_recorder.cc)
if(ANDROID)
  list(APPEND CAPTURE_SOURCES src/android_imu_source.cc)
endif()

add_library(capture STATIC ${CAPTURE_SOURCES})
add_library(imu_bench::capture ALIAS capture)
target_include_directories(capture PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(capture PUBLIC imu_core Threads::Threads)
if(ANDROID)
  target_link_libraries(capture PUBLIC android log)
endif()
if(COMMAND imu_bench_set_warnings)
  imu_bench_set_warnings(capture)
endif()

if(IMU_BENCH_BUILD_TESTS AND TARGET GTest::gtest_main)
  foreach(name spsc_ring_buffer session_recorder)
    add_executable(${name}_test test/${name}_test.cc)
    target_link_libraries(${name}_test PRIVATE capture GTest::gtest_main)
    imu_bench_set_warnings(${name}_test)
    gtest_discover_tests(${name}_test DISCOVERY_TIMEOUT 60)
  endforeach()
endif()
