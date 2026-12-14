#include "cli.h"

#include "compression_lab/status.h"
#include "compression_lab/version.h"

#include <string.h>

static int write_help(FILE *out) {
    int written = fprintf(
        out,
        "compression-lab %s\n"
        "Educational lossless compression laboratory (native core scaffold).\n\n"
        "Usage:\n"
        "  compression-lab --help | -h\n"
        "  compression-lab --version | -V\n\n"
        "Options:\n"
        "  -h, --help       Show this help message and exit\n"
        "  -V, --version    Show the core version and exit\n\n"
        "Note: Compression commands are not implemented yet.\n",
        clab_version_string()
    );
    return written >= 0 ? CLAB_EXIT_SUCCESS : CLAB_EXIT_INTERNAL;
}

static int write_version(FILE *out) {
    int written = fprintf(out, "compression-lab %s\n", clab_version_string());
    return written >= 0 ? CLAB_EXIT_SUCCESS : CLAB_EXIT_INTERNAL;
}

static int write_usage_error(FILE *err, const char *message) {
    int written = fprintf(
        err,
        "%s\nRun 'compression-lab --help' for usage.\n",
        message
    );
    return written >= 0 ? CLAB_EXIT_USAGE : CLAB_EXIT_INTERNAL;
}

int clab_cli_run(int argc, char *const argv[], FILE *out, FILE *err) {
    if (out == NULL || err == NULL) {
        return CLAB_EXIT_INTERNAL;
    }

    if (argc <= 1 || argv == NULL || argv[1] == NULL) {
        return write_usage_error(err, "No command or option provided.");
    }

    if (argc == 2) {
        const char *arg = argv[1];
        if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
            return write_help(out);
        }
        if (strcmp(arg, "--version") == 0 || strcmp(arg, "-V") == 0) {
            return write_version(out);
        }
    }

    return write_usage_error(err, "Unknown or unsupported arguments.");
}
