set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

cmake_minimum_required(VERSION 3.20)

project(dynamic_array LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(dynamic_array INTERFACE)
target_include_directories(dynamic_array INTERFACE include)

find_package(GTest REQUIRED)

enable_testing()

add_executable(array_tests tests/ArrayTests.cpp)
target_link_libraries(array_tests PRIVATE dynamic_array GTest::gtest_main)

target_compile_options(array_tests PRIVATE -Wall -Wextra -Wpedantic)

option(ENABLE_SANITIZERS "Build tests with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(ENABLE_SANITIZERS)
  target_compile_options(array_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(array_tests PRIVATE -fsanitize=address,undefined)
endif()

include(GoogleTest)
gtest_discover_tests(array_tests)
