cmake_minimum_required(VERSION 3.25)

project(ansi VERSION 0.1.1 LANGUAGES CXX)

option(ANSI_BUILD_TESTS "Build the ansi test suite" OFF)

include(GNUInstallDirs)

add_library(ansi INTERFACE)
add_library(ansi::ansi ALIAS ansi)

target_compile_features(ansi INTERFACE cxx_std_23)
target_include_directories(ansi INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

add_executable(ansi_demo src/main.cpp)
target_link_libraries(ansi_demo PRIVATE ansi)
target_compile_options(ansi_demo PRIVATE
    "$<BUILD_INTERFACE:-Wall;-Wextra;-Wpedantic>"
)

if(ANSI_BUILD_TESTS)
    enable_testing()

    find_package(Catch2 REQUIRED)
    file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS
         ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
    add_executable(ansi_tests ${TEST_SOURCES})
    target_link_libraries(ansi_tests PRIVATE ansi Catch2::Catch2WithMain)
    target_compile_definitions(ansi_tests PRIVATE
        ANSI_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")

    include(Catch)
    catch_discover_tests(ansi_tests)
endif()

install(TARGETS ansi EXPORT ansiTargets)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT ansiTargets
        FILE ansiConfig.cmake
        NAMESPACE ansi::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ansi)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/ansiConfigVersion.cmake
    COMPATIBILITY SameMajorVersion)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/ansiConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ansi)
