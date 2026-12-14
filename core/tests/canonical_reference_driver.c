#include "compression_lab/canonical_codes.h"
#include "compression_lab/huffman_lengths.h"
#include <stdio.h>

int main(void)
{
    int mode;
    while ((mode = getchar()) != EOF) {
        uint8_t input[256], lengths[256];
        clab_canonical_code_t codes[256];
        if (fread(input, 1, sizeof(input), stdin) != sizeof(input)) return 1;
        if (mode == 'H') {
            clab_histogram_t histogram;
            clab_huffman_tree_t tree;
            if (clab_histogram_init(&histogram) != CLAB_STATUS_OK ||
                clab_histogram_update(&histogram, input, sizeof(input)) != CLAB_STATUS_OK ||
                clab_huffman_tree_build(&histogram, &tree) != CLAB_STATUS_OK ||
                clab_huffman_lengths(&tree, lengths) != CLAB_STATUS_OK) return 2;
        } else if (mode == 'L') {
            for (size_t i = 0; i < 256; ++i) lengths[i] = input[i];
        } else {
            return 3;
        }
        if (clab_canonical_codes(lengths, codes) != CLAB_STATUS_OK) return 4;
        if (fwrite(lengths, 1, sizeof(lengths), stdout) != sizeof(lengths)) return 5;
        for (size_t i = 0; i < 256; ++i) {
            if (fputc(codes[i].length, stdout) == EOF ||
                fwrite(codes[i].bytes, 1, sizeof(codes[i].bytes), stdout) != sizeof(codes[i].bytes)) return 5;
        }
    }
    return ferror(stdin) || fflush(stdout) == EOF ? 6 : 0;
}
