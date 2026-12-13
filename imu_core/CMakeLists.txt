# Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
#
# imu_core: pure C++17 statistics and session format. No Android code.

add_library(imu_core STATIC
  src/allan.cc
  src/analyzer.cc
  src/jitter.cc
  src/outliers.cc
  src/report_format.cc
  src/session_codec.cc
  src/session_file.cc
  src/synthetic.cc
  src/types.cc)
add_library(imu_bench::imu_core ALIAS imu_core)
target_include_directories(imu_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(imu_core PUBLIC cxx_std_17)
if(COMMAND imu_bench_set_warnings)
  imu_bench_set_warnings(imu_core)
endif()

if(IMU_BENCH_BUILD_TESTS AND TARGET GTest::gtest_main)
  foreach(name allan analyzer jitter outliers running_stats session_codec)
    add_executable(${name}_test test/${name}_test.cc)
    target_link_libraries(${name}_test PRIVATE imu_core GTest::gtest_main)
    imu_bench_set_warnings(${name}_test)
    gtest_discover_tests(${name}_test DISCOVERY_TIMEOUT 60)
  endforeach()
endif()
