#include "compression_lab/huffman_decoder.h"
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
int main(void) {
    const uint8_t data[] = {65, 66, 82, 65, 67, 65, 68, 65, 66, 82, 65};
    uint8_t packed[128], temp[128], output[128], snapshot[128];
    size_t written = 0, n = 0, work = 0;
    CHECK(clab_huffman_encode(data, sizeof data, 11, 128, temp, sizeof temp, packed, sizeof packed,
                              &written) == CLAB_STATUS_OK);
    CHECK(written == 41);
    CHECK(clab_huffman_decode_measure(packed, written, 41, 11, &n, &work) == CLAB_STATUS_OK &&
          n == 11 && work == 11);
    size_t result = 9;
    CHECK(clab_huffman_decode(packed, written, 41, 11, temp, 11, output, 11, &result) ==
              CLAB_STATUS_OK &&
          result == 11 && !memcmp(output, data, 11));
    memset(output, 0xa5, sizeof output);
    memcpy(snapshot, output, sizeof output);
    result = 77;
    CHECK(clab_huffman_decode(packed, written, 41, 11, temp, 10, output, sizeof output, &result) ==
          CLAB_STATUS_RESOURCE_LIMIT);
    CHECK(result == 77 && !memcmp(output, snapshot, sizeof output));
    CHECK(clab_huffman_decode(packed, written, 41, 11, temp, sizeof temp, output, 10, &result) ==
          CLAB_STATUS_RESOURCE_LIMIT);
    CHECK(result == 77 && !memcmp(output, snapshot, sizeof output));
    CHECK(clab_huffman_decode(packed, written, 40, 11, temp, sizeof temp, output, sizeof output,
                              &result) == CLAB_STATUS_RESOURCE_LIMIT);
    CHECK(clab_huffman_decode(packed, written, 41, 10, temp, sizeof temp, output, sizeof output,
                              &result) == CLAB_STATUS_RESOURCE_LIMIT);
    packed[24] ^= 1u;
    CHECK(clab_huffman_decode(packed, written, 41, 11, temp, sizeof temp, output, sizeof output,
                              &result) == CLAB_STATUS_MALFORMED_INPUT);
    CHECK(result == 77 && !memcmp(output, snapshot, sizeof output));
    n = 22;
    work = 33;
    CHECK(clab_huffman_decode_measure(NULL, 0, 0, 0, &n, &work) == CLAB_STATUS_INVALID_ARGUMENT &&
          n == 22 && work == 33);
    CHECK(clab_huffman_decode_measure(packed, written, 41, 11, &n, &n) ==
          CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_huffman_encode(NULL, 0, 0, 128, NULL, 0, packed, sizeof packed, &written) ==
          CLAB_STATUS_OK);
    CHECK(clab_huffman_decode(packed, written, 28, 0, NULL, 0, NULL, 0, &result) ==
              CLAB_STATUS_OK &&
          result == 0);
    return 0;
}
