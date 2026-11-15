cmake_minimum_required(VERSION 3.25)

project(ansi VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(ansi INTERFACE)
target_include_directories(ansi INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_options(ansi INTERFACE -Wall -Wextra -Wpedantic)
target_compile_definitions(ansi INTERFACE
    ANSI_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")

add_executable(ansi_demo src/main.cpp)
target_link_libraries(ansi_demo PRIVATE ansi)
target_compile_definitions(ansi_demo PRIVATE
    ANSI_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")

find_package(Catch2 REQUIRED)
file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
add_executable(tests ${TEST_SOURCES})
target_link_libraries(tests PRIVATE ansi Catch2::Catch2WithMain)

include(CTest)
include(Catch)
catch_discover_tests(tests)