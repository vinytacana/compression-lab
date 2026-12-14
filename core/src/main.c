#include "cli.h"

#include <stdio.h>

int main(int argc, char *argv[]) {
    return clab_cli_run(argc, argv, stdout, stderr);
}
