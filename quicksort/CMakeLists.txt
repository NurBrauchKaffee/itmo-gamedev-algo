cmake_minimum_required(VERSION 3.20)

project(quicksort LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(quicksort INTERFACE)
target_include_directories(quicksort INTERFACE include)

find_package(GTest REQUIRED)

enable_testing()

add_executable(quicksort_tests tests/QuickSortTests.cpp)
target_link_libraries(quicksort_tests PRIVATE quicksort GTest::gtest_main)
target_include_directories(
  quicksort_tests
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_options(quicksort_tests PRIVATE -Wall -Wextra -Wpedantic)

include(GoogleTest)
gtest_discover_tests(quicksort_tests)

add_executable(threshold_benchmark benchmarks/ThresholdBenchmark.cpp)
target_link_libraries(threshold_benchmark PRIVATE quicksort)
target_compile_options(
  threshold_benchmark
  PRIVATE
    -O3
    -DNDEBUG
    -Wall
    -Wextra
    -Wpedantic
)
