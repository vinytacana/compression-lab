#include "compression_lab/huf1.h"
#include "compression_lab/huffman_decoder.h"
#include "compression_lab/huffman_encoder.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
    uint8_t input[65536], output[65536], workspace[65536];
    size_t n = fread(input, 1, sizeof input, stdin), size = 0, work = 0, written = 42;
    if (argc != 2)
        return 5;
    memset(output, 0xa5, sizeof output);
    clab_status_t st;
    if (argv[1][0] == 'd') {
        st = clab_huffman_decode_measure(input, n, sizeof input, sizeof output, &size, &work);
        if (st == CLAB_STATUS_OK)
            st = clab_huffman_decode(input, n, sizeof input, sizeof output, workspace,
                                     sizeof workspace, output, sizeof output, &written);
    } else if (argv[1][0] == 'p') {
        clab_huf1_view_t view;
        st = clab_huf1_parse(input, n, sizeof output, &view);
        size = 0;
        written = 0;
    } else if (argv[1][0] == 'e') {
        st = clab_huffman_encode_measure(input, n, sizeof input, sizeof output, &size, &work);
        if (st == CLAB_STATUS_OK)
            st = clab_huffman_encode(input, n, sizeof input, sizeof output, workspace,
                                     sizeof workspace, output, sizeof output, &written);
    } else
        return 5;
    if (st != CLAB_STATUS_OK) {
        for (size_t i = 0; i < sizeof output; i++)
            if (output[i] != 0xa5)
                return 4;
        if (written != 42)
            return 4;
        return st == CLAB_STATUS_MALFORMED_INPUT ? 3 : 6;
    }
    if (size != written || fwrite(output, 1, written, stdout) != written)
        return 7;
    return 0;
}
