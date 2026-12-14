#include "../src/huffman_encoder_internal.h"
#include "compression_lab/huf1.h"
#include "compression_lab/huffman_encoder.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)
static const uint8_t golden[] = {0x48, 0x55, 0x46, 0x31, 0,    0,    11,   0,   0,    0, 0,
                                 0,    0,    0,    23,   0,    0,    0,    0,   0,    0, 0,
                                 5,    0,    0x5f, 0x6b, 0xe9, 0x9a, 0x41, 1,   0x42, 3, 0x43,
                                 4,    0x44, 4,    0x52, 2,    0x69, 0xcf, 0x68};
int main(void) {
    const uint8_t data[] = {65, 66, 82, 65, 67, 65, 68, 65, 66, 82, 65};
    uint8_t out[128], scratch[64], before[128];
    size_t total = 99, work = 99, written = 99;
    CHECK(clab_huffman_encode_measure(data, sizeof data, 11, 128, &total, &work) ==
              CLAB_STATUS_OK &&
          total == 41 && work == 3);
    CHECK(clab_huffman_encode(data, sizeof data, 11, 128, scratch, sizeof scratch, out, sizeof out,
                              &written) == CLAB_STATUS_OK &&
          written == 41 && !memcmp(out, golden, 41));
    clab_huf1_view_t view;
    CHECK(clab_huf1_parse(out, written, 11, &view) == CLAB_STATUS_OK);
    memset(out, 0xa5, sizeof out);
    memcpy(before, out, sizeof out);
    written = 77;
    CHECK(clab_huffman_encode(data, sizeof data, 11, 128, scratch, 2, out, sizeof out, &written) ==
          CLAB_STATUS_RESOURCE_LIMIT);
    CHECK(written == 77 && !memcmp(out, before, sizeof out));
    CHECK(clab_huffman_encode(data, sizeof data, 11, 128, scratch, sizeof scratch, out, 40,
                              &written) == CLAB_STATUS_RESOURCE_LIMIT);
    CHECK(written == 77 && !memcmp(out, before, sizeof out));
    CHECK(clab_huffman_encode(data, sizeof data, 10, 128, scratch, sizeof scratch, out, sizeof out,
                              &written) == CLAB_STATUS_RESOURCE_LIMIT);
    CHECK(clab_huffman_encode(data, sizeof data, 11, 40, scratch, sizeof scratch, out, sizeof out,
                              &written) == CLAB_STATUS_RESOURCE_LIMIT);
    CHECK(written == 77 && !memcmp(out, before, sizeof out));
    total = 9;
    work = 8;
    CHECK(clab_huffman_encode_measure(data, sizeof data, 10, 128, &total, &work) ==
              CLAB_STATUS_RESOURCE_LIMIT &&
          total == 9 && work == 8);
    CHECK(clab_huffman_encode_measure(NULL, 1, 10, 128, &total, &work) ==
          CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_huffman_encode_measure(data, sizeof data, 11, 128, &total, &total) ==
          CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_huffman_encode(NULL, 0, 0, 28, NULL, 0, out, 28, &written) == CLAB_STATUS_OK &&
          written == 28);
    CHECK(clab_huf1_parse(out, written, 0, &view) == CLAB_STATUS_OK);
    uint64_t frequencies[256] = {0}, computed = 17;
    uint8_t lengths[256] = {0};
    frequencies[0] = UINT64_MAX;
    lengths[0] = 2;
    CHECK(clab_encoder_payload_bits(frequencies, lengths, &computed) ==
              CLAB_STATUS_RESOURCE_LIMIT &&
          computed == 17);
    frequencies[0] = UINT64_MAX;
    lengths[0] = 1;
    frequencies[1] = 1;
    lengths[1] = 1;
    CHECK(clab_encoder_payload_bits(frequencies, lengths, &computed) ==
              CLAB_STATUS_RESOURCE_LIMIT &&
          computed == 17);
    frequencies[1] = 0;
    CHECK(clab_encoder_payload_bits(frequencies, lengths, &computed) == CLAB_STATUS_OK &&
          computed == UINT64_MAX);
    return 0;
}
