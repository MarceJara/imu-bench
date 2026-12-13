# Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

add_executable(imu_analyze main.cc)
target_link_libraries(imu_analyze PRIVATE imu_core)
imu_bench_set_warnings(imu_analyze)

if(IMU_BENCH_BUILD_TESTS)
  # Smoke test of the full CLI path: generate, analyze, dump.
  set(_session ${CMAKE_CURRENT_BINARY_DIR}/cli_smoke.imupb)
  add_test(NAME cli_generate
           COMMAND imu_analyze generate ${_session} --seconds 20 --rate 200 --seed 3)
  add_test(NAME cli_analyze
           COMMAND imu_analyze analyze ${_session} --json
                   --allan-csv ${CMAKE_CURRENT_BINARY_DIR}/cli_smoke_allan.csv)
  add_test(NAME cli_dump COMMAND imu_analyze dump ${_session} --limit 5)
  add_test(NAME cli_bad_usage COMMAND imu_analyze analyze)
  set_tests_properties(cli_analyze cli_dump PROPERTIES DEPENDS cli_generate)
  set_tests_properties(cli_analyze PROPERTIES PASS_REGULAR_EXPRESSION "\"noise_density\"")
  set_tests_properties(cli_bad_usage PROPERTIES WILL_FAIL TRUE)
endif()
