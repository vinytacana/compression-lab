if(NOT DEFINED TARGET_EXE OR NOT DEFINED EXPECTED_EXIT)
    message(FATAL_ERROR "TARGET_EXE and EXPECTED_EXIT must be defined.")
endif()

set(_cmd "${TARGET_EXE}")
if(DEFINED CLI_ARG AND NOT CLI_ARG STREQUAL "")
    list(APPEND _cmd "${CLI_ARG}")
endif()

execute_process(
    COMMAND ${_cmd}
    RESULT_VARIABLE _rc
    OUTPUT_VARIABLE _stdout
    ERROR_VARIABLE _stderr
)

if(NOT _rc EQUAL EXPECTED_EXIT)
    message(FATAL_ERROR
        "Expected exit code ${EXPECTED_EXIT}, got ${_rc}.\n"
        "stdout:\n${_stdout}\nstderr:\n${_stderr}"
    )
endif()

if(DEFINED EXPECTED_STDOUT_REGEX AND NOT _stdout MATCHES "${EXPECTED_STDOUT_REGEX}")
    message(FATAL_ERROR
        "stdout did not match '${EXPECTED_STDOUT_REGEX}'.\nstdout:\n${_stdout}"
    )
endif()

if(DEFINED EXPECTED_STDERR_REGEX AND NOT _stderr MATCHES "${EXPECTED_STDERR_REGEX}")
    message(FATAL_ERROR
        "stderr did not match '${EXPECTED_STDERR_REGEX}'.\nstderr:\n${_stderr}"
    )
endif()
