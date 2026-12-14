#include "compression_lab/huffman_encoder.h"
#include <stdint.h>
#include <stdio.h>
int main(void) {
    uint8_t in[4096], out[10000], work[8192];
    size_t n = fread(in, 1, sizeof in, stdin), written = 0, size = 0, need = 0;
    if (ferror(stdin) || fgetc(stdin) != EOF || ferror(stdin)) return 8;
    if (clab_huffman_encode_measure(in, n, 4096, sizeof out, &size, &need) != CLAB_STATUS_OK ||
        need > sizeof work)
        return 1;
    if (clab_huffman_encode(in, n, 4096, sizeof out, work, sizeof work, out, sizeof out,
                            &written) != CLAB_STATUS_OK ||
        size != written)
        return 2;
    if (fwrite(out, 1, written, stdout) != written)
        return 3;
    return 0;
}
