cmake_minimum_required(VERSION 3.20)

project(hammurabi LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(-Wall -Wextra -Wpedantic)

add_library(hammurabi_core
    src/game.cpp
    src/save_manager.cpp
)
target_include_directories(hammurabi_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(hammurabi src/main.cpp)
target_link_libraries(hammurabi PRIVATE hammurabi_core)

include(CTest)

if(BUILD_TESTING)
    add_executable(hammurabi_tests tests/test_game.cpp)
    target_link_libraries(hammurabi_tests PRIVATE hammurabi_core)

    add_test(NAME game_logic COMMAND hammurabi_tests)

    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_FOUND)
        add_test(NAME integration
            COMMAND Python3::Interpreter
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration.py
                $<TARGET_FILE:hammurabi>
        )
        set_tests_properties(integration PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
            TIMEOUT 120
        )
    endif()
endif()
