#include "cli.h"
#include "compression_lab/status.h"

#include <stdio.h>
#include <signal.h>

int main(int argc, char *argv[]) {
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
        return CLAB_EXIT_INTERNAL;
    if (setvbuf(stdin, NULL, _IONBF, 0) != 0)
        return CLAB_EXIT_INTERNAL;
    int status = clab_cli_run(argc, argv, stdout, stderr);
    int stdout_failed = fflush(stdout) == EOF || ferror(stdout);
    int stderr_failed = fflush(stderr) == EOF || ferror(stderr);
    if (status == CLAB_EXIT_SUCCESS && (stdout_failed || stderr_failed))
        return CLAB_EXIT_INTERNAL;
    return status;
}
