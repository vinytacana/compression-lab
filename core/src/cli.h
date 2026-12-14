#ifndef COMPRESSION_LAB_CLI_INTERNAL_H
#define COMPRESSION_LAB_CLI_INTERNAL_H

#include <stdio.h>

/**
 * Executes the Compression Lab CLI command dispatcher using the supplied streams.
 */
int clab_cli_run(int argc, char *const argv[], FILE *out, FILE *err);

#endif /* COMPRESSION_LAB_CLI_INTERNAL_H */
