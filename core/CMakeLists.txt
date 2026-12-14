cmake_minimum_required(VERSION 3.22)

project(
    compression_lab
    VERSION 0.1.0
    DESCRIPTION "Educational compression laboratory native C17 core"
    LANGUAGES C
)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
    message(FATAL_ERROR
        "In-source builds are not supported. "
        "Run CMake out-of-source, e.g.: cmake -S core -B build"
    )
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "RelWithDebInfo" "MinSizeRel")
endif()

option(COMPRESSION_LAB_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)

add_library(compression_lab_build_options INTERFACE)
target_compile_features(compression_lab_build_options INTERFACE c_std_17)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    target_compile_options(compression_lab_build_options INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wconversion
        -Wsign-conversion
        -Wstrict-prototypes
        -Wmissing-prototypes
        -Wold-style-definition
        -Wundef
        -Wformat=2
        -Wcast-qual
        -Wwrite-strings
        -Wvla
    )
    if(COMPRESSION_LAB_WARNINGS_AS_ERRORS)
        target_compile_options(compression_lab_build_options INTERFACE -Werror)
    endif()
else()
    message(FATAL_ERROR "Unsupported C compiler '${CMAKE_C_COMPILER_ID}'. Expected GCC or Clang.")
endif()

add_library(compression_lab_core STATIC
    src/status.c
    src/version.c
)
add_library(compression_lab::core ALIAS compression_lab_core)

set_target_properties(compression_lab_core PROPERTIES
    C_STANDARD 17
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)

target_compile_features(compression_lab_core PUBLIC c_std_17)

target_include_directories(compression_lab_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(compression_lab_core
    PRIVATE
        compression_lab_build_options
)

add_executable(compression-lab
    src/cli.c
    src/main.c
)

set_target_properties(compression-lab PROPERTIES
    C_STANDARD 17
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)

target_link_libraries(compression-lab
    PRIVATE
        compression_lab::core
        compression_lab_build_options
)

include(CTest)

if(BUILD_TESTING)
    add_executable(test_core_smoke
        tests/test_core_smoke.c
    )

    set_target_properties(test_core_smoke PROPERTIES
        C_STANDARD 17
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF
    )

    target_link_libraries(test_core_smoke
        PRIVATE
            compression_lab::core
            compression_lab_build_options
    )

    add_test(
        NAME core_smoke
        COMMAND test_core_smoke
    )

    add_test(
        NAME cli_version
        COMMAND ${CMAKE_COMMAND}
            -DTARGET_EXE=$<TARGET_FILE:compression-lab>
            -DCLI_ARG=--version
            -DEXPECTED_EXIT=0
            "-DEXPECTED_STDOUT_REGEX=^compression-lab 0\\.1\\.0"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_cli_exit.cmake
    )

    add_test(
        NAME cli_short_version
        COMMAND ${CMAKE_COMMAND}
            -DTARGET_EXE=$<TARGET_FILE:compression-lab>
            -DCLI_ARG=-V
            -DEXPECTED_EXIT=0
            "-DEXPECTED_STDOUT_REGEX=^compression-lab 0\\.1\\.0"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_cli_exit.cmake
    )

    add_test(
        NAME cli_help
        COMMAND ${CMAKE_COMMAND}
            -DTARGET_EXE=$<TARGET_FILE:compression-lab>
            -DCLI_ARG=--help
            -DEXPECTED_EXIT=0
            "-DEXPECTED_STDOUT_REGEX=Usage:.*--version"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_cli_exit.cmake
    )

    add_test(
        NAME cli_short_help
        COMMAND ${CMAKE_COMMAND}
            -DTARGET_EXE=$<TARGET_FILE:compression-lab>
            -DCLI_ARG=-h
            -DEXPECTED_EXIT=0
            "-DEXPECTED_STDOUT_REGEX=Usage:.*--help"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_cli_exit.cmake
    )

    add_test(
        NAME cli_no_args_usage
        COMMAND ${CMAKE_COMMAND}
            -DTARGET_EXE=$<TARGET_FILE:compression-lab>
            -DEXPECTED_EXIT=2
            "-DEXPECTED_STDERR_REGEX=No command or option provided\\."
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_cli_exit.cmake
    )

    add_test(
        NAME cli_unknown_option_usage
        COMMAND ${CMAKE_COMMAND}
            -DTARGET_EXE=$<TARGET_FILE:compression-lab>
            -DCLI_ARG=--unknown-flag
            -DEXPECTED_EXIT=2
            "-DEXPECTED_STDERR_REGEX=Unknown or unsupported arguments\\."
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_cli_exit.cmake
    )
endif()
