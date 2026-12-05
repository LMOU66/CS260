cmake_minimum_required(VERSION 3.16)
project(mst_bench CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# One fixed optimization setting for both algorithms (report Section 7.5).
set(MST_FLAGS "-O2")
set(CMAKE_CXX_FLAGS_RELEASE "${MST_FLAGS}")
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra)

# Same source, two builds: timing (no counters) and instrumented counting.
add_executable(bench_time src/bench.cpp)
add_executable(bench_count src/bench.cpp)
target_compile_definitions(bench_count PRIVATE MST_COUNT)
foreach(t bench_time bench_count)
  target_compile_definitions(${t} PRIVATE MST_FLAGS="${MST_FLAGS}")
endforeach()

add_executable(tests src/tests.cpp)
enable_testing()
add_test(NAME tests COMMAND tests)
