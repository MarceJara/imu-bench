# Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
#
# imu_bench_set_warnings(<target>): the warning set of this project.

function(imu_bench_set_warnings target)
  if(MSVC)
    # C4324 ("structure was padded due to alignment specifier") is the
    # purpose of alignas in SpscRingBuffer: it keeps the producer and
    # consumer indexes on separate cache lines.
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /wd4324)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    if(IMU_BENCH_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion
      -Wnon-virtual-dtor -Wold-style-cast -Wcast-align -Wnull-dereference)
    if(IMU_BENCH_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

if(NOT MSVC)
  if(IMU_BENCH_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
  endif()
  if(IMU_BENCH_TSAN)
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
    add_link_options(-fsanitize=thread)
  endif()
endif()
