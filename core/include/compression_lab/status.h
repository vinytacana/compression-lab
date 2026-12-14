#ifndef COMPRESSION_LAB_STATUS_H
#define COMPRESSION_LAB_STATUS_H

/**
 * Status codes returned by the Compression Lab core library.
 */
typedef enum clab_status {
    CLAB_STATUS_OK = 0,
    CLAB_STATUS_INVALID_ARGUMENT = 1,
    CLAB_STATUS_MALFORMED_INPUT = 2,
    CLAB_STATUS_RESOURCE_LIMIT = 3,
    CLAB_STATUS_IO_ERROR = 4,
    CLAB_STATUS_INTERNAL_ERROR = 5,
    CLAB_STATUS_UNSUPPORTED = 6
} clab_status_t;

/**
 * Process exit codes used by the Compression Lab CLI.
 */
typedef enum clab_exit_code {
    CLAB_EXIT_SUCCESS = 0,
    CLAB_EXIT_USAGE = 2,
    CLAB_EXIT_MALFORMED = 3,
    CLAB_EXIT_RESOURCE_LIMIT = 4,
    CLAB_EXIT_INTERNAL = 5
} clab_exit_code_t;

/**
 * Returns a stable human-readable description for a core status code.
 */
const char *clab_status_string(clab_status_t status);

/**
 * Maps a core status code to the corresponding CLI process exit code.
 */
int clab_status_to_exit_code(clab_status_t status);

#endif /* COMPRESSION_LAB_STATUS_H */
