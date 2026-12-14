#include "compression_lab/status.h"

const char *clab_status_string(clab_status_t status) {
    switch (status) {
    case CLAB_STATUS_OK:
        return "ok";
    case CLAB_STATUS_INVALID_ARGUMENT:
        return "invalid argument";
    case CLAB_STATUS_MALFORMED_INPUT:
        return "malformed input";
    case CLAB_STATUS_RESOURCE_LIMIT:
        return "resource limit exceeded";
    case CLAB_STATUS_IO_ERROR:
        return "i/o error";
    case CLAB_STATUS_INTERNAL_ERROR:
        return "internal error";
    case CLAB_STATUS_UNSUPPORTED:
        return "unsupported operation";
    default:
        return "unknown status";
    }
}

int clab_status_to_exit_code(clab_status_t status) {
    switch (status) {
    case CLAB_STATUS_OK:
        return CLAB_EXIT_SUCCESS;
    case CLAB_STATUS_INVALID_ARGUMENT:
    case CLAB_STATUS_UNSUPPORTED:
        return CLAB_EXIT_USAGE;
    case CLAB_STATUS_MALFORMED_INPUT:
        return CLAB_EXIT_MALFORMED;
    case CLAB_STATUS_RESOURCE_LIMIT:
        return CLAB_EXIT_RESOURCE_LIMIT;
    case CLAB_STATUS_IO_ERROR:
    case CLAB_STATUS_INTERNAL_ERROR:
    default:
        return CLAB_EXIT_INTERNAL;
    }
}
