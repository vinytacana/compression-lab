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
option(COMPRESSION_LAB_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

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

if(COMPRESSION_LAB_ENABLE_SANITIZERS)
    include(CMakePushCheckState)
    include(CheckCSourceCompiles)

    cmake_push_check_state(RESET)
    set(CMAKE_REQUIRED_FLAGS "-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all")
    set(CMAKE_REQUIRED_LINK_OPTIONS "-fsanitize=address,undefined")
    check_c_source_compiles(
        "int main(void) { return 0; }\n"
        COMPRESSION_LAB_HAS_ASAN_UBSAN
    )
    cmake_pop_check_state()

    if(NOT COMPRESSION_LAB_HAS_ASAN_UBSAN)
        message(FATAL_ERROR
            "COMPRESSION_LAB_ENABLE_SANITIZERS=ON requested, but compiling and linking "
            "with -fsanitize=address,undefined failed for ${CMAKE_C_COMPILER_ID}. "
            "Ensure the compiler sanitizer runtime libraries are installed."
        )
    endif()

    target_compile_options(compression_lab_build_options INTERFACE
        -fsanitize=address,undefined
        -fno-omit-frame-pointer
        -fno-sanitize-recover=all
    )
    target_link_options(compression_lab_build_options INTERFACE
        -fsanitize=address,undefined
    )
endif()

add_library(compression_lab_core STATIC
    src/status.c
    src/histogram.c
    src/min_heap.c
    src/huffman_tree.c
    src/huffman_lengths.c
    src/canonical_codes.c
    src/bitstream.c
    src/huf1.c
    src/crc32.c
    src/huffman_encoder.c
    src/huffman_decoder.c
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
    src/demo.c
    src/menu.c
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
    add_executable(test_huffman_decoder tests/test_huffman_decoder.c)
    target_link_libraries(test_huffman_decoder PRIVATE compression_lab::core compression_lab_build_options)
    add_test(NAME huffman_decoder COMMAND test_huffman_decoder)
    add_executable(decoder_reference_driver tests/decoder_reference_driver.c)
    target_link_libraries(decoder_reference_driver PRIVATE compression_lab::core compression_lab_build_options)
    add_executable(test_crc32 tests/test_crc32.c)
    target_link_libraries(test_crc32 PRIVATE compression_lab::core compression_lab_build_options)
    add_test(NAME crc32 COMMAND test_crc32)
    add_executable(test_huffman_encoder tests/test_huffman_encoder.c)
    target_link_libraries(test_huffman_encoder PRIVATE compression_lab::core compression_lab_build_options)
    add_test(NAME huffman_encoder COMMAND test_huffman_encoder)
    add_executable(huffman_encoder_reference_driver tests/huffman_encoder_reference_driver.c)
    target_link_libraries(huffman_encoder_reference_driver PRIVATE compression_lab::core compression_lab_build_options)
    add_executable(test_huf1 tests/test_huf1.c)
    target_link_libraries(test_huf1 PRIVATE compression_lab::core compression_lab_build_options)
    add_test(NAME huf1 COMMAND test_huf1)
    add_executable(test_bitstream tests/test_bitstream.c)
    target_link_libraries(test_bitstream PRIVATE compression_lab::core compression_lab_build_options)
    set_target_properties(test_bitstream PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME bitstream COMMAND test_bitstream)

    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME cli_files COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cli_files.py $<TARGET_FILE:compression-lab>)
    add_test(NAME audit_reference_regressions COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_audit_regressions.py ${Python3_EXECUTABLE}
        $<TARGET_FILE:decoder_reference_driver> $<TARGET_FILE:huf1_reference_driver>
        $<TARGET_FILE:huffman_encoder_reference_driver> ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    add_test(NAME huffman_decoder_reference COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_huffman_decoder_reference.py $<TARGET_FILE:decoder_reference_driver>)
    add_test(NAME huffman_encoder_reference COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_huffman_encoder_reference.py $<TARGET_FILE:huffman_encoder_reference_driver>)
    add_executable(huf1_reference_driver tests/huf1_reference_driver.c)
    set_target_properties(test_huffman_decoder decoder_reference_driver test_crc32
        test_huffman_encoder huffman_encoder_reference_driver test_huf1
        huf1_reference_driver PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    foreach(native_test_target IN ITEMS test_huffman_decoder decoder_reference_driver test_crc32
            test_huffman_encoder huffman_encoder_reference_driver test_huf1 huf1_reference_driver)
        get_target_property(test_standard ${native_test_target} C_STANDARD)
        get_target_property(test_required ${native_test_target} C_STANDARD_REQUIRED)
        get_target_property(test_extensions ${native_test_target} C_EXTENSIONS)
        if(NOT test_standard STREQUAL "17" OR NOT test_required OR test_extensions)
            message(FATAL_ERROR "${native_test_target} must use strict C17")
        endif()
    endforeach()
    target_link_libraries(huf1_reference_driver PRIVATE compression_lab::core compression_lab_build_options)
    add_test(NAME huf1_reference COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_huf1_reference.py $<TARGET_FILE:huf1_reference_driver>)
    add_executable(canonical_reference_driver tests/canonical_reference_driver.c)
    target_link_libraries(canonical_reference_driver PRIVATE compression_lab::core compression_lab_build_options)
    set_target_properties(canonical_reference_driver PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME canonical_reference
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_canonical_reference.py
                $<TARGET_FILE:canonical_reference_driver>)

    add_executable(test_canonical_codes tests/test_canonical_codes.c)
    target_link_libraries(test_canonical_codes PRIVATE compression_lab::core compression_lab_build_options)
    set_target_properties(test_canonical_codes PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME canonical_codes COMMAND test_canonical_codes)

    add_executable(test_huffman_lengths tests/test_huffman_lengths.c)
    target_link_libraries(test_huffman_lengths PRIVATE compression_lab::core compression_lab_build_options)
    set_target_properties(test_huffman_lengths PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME huffman_lengths COMMAND test_huffman_lengths)

    add_executable(test_huffman_tree tests/test_huffman_tree.c)
    target_link_libraries(test_huffman_tree PRIVATE compression_lab::core compression_lab_build_options)
    set_target_properties(test_huffman_tree PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME huffman_tree COMMAND test_huffman_tree)

    add_executable(test_min_heap tests/test_min_heap.c)
    target_link_libraries(test_min_heap PRIVATE compression_lab::core compression_lab_build_options)
    set_target_properties(test_min_heap PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME min_heap COMMAND test_min_heap)

    add_executable(test_histogram tests/test_histogram.c)
    target_link_libraries(test_histogram PRIVATE compression_lab::core compression_lab_build_options)
    set_target_properties(test_histogram PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME histogram COMMAND test_histogram)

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

if(BUILD_TESTING)
  add_executable(test_trace tests/test_trace.c)
  target_link_libraries(test_trace PRIVATE compression_lab::core compression_lab_build_options)
  set_target_properties(test_trace PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
  add_test(NAME trace COMMAND test_trace)
endif()
if(BUILD_TESTING)
  add_executable(test_trace_invariants tests/test_trace_invariants.c)
  target_link_libraries(test_trace_invariants PRIVATE compression_lab::core compression_lab_build_options)
  set_target_properties(test_trace_invariants PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  add_test(NAME trace_invariants COMMAND test_trace_invariants)
endif()

if(BUILD_TESTING)
    add_test(NAME cli_demo COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cli_demo.py $<TARGET_FILE:compression-lab>)
endif()
