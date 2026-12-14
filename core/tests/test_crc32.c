#include "compression_lab/crc32.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)
int main(void) {
    static const uint8_t sample[] = {0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39};
    clab_crc32_t crc;
    uint32_t value = 7;
    CHECK(clab_crc32_init(&crc) == CLAB_STATUS_OK);
    CHECK(clab_crc32_final(&crc, &value) == CLAB_STATUS_OK && value == 0);
    CHECK(clab_crc32_update(&crc, sample, 4) == CLAB_STATUS_OK);
    CHECK(clab_crc32_update(&crc, sample + 4, 5) == CLAB_STATUS_OK);
    CHECK(clab_crc32_final(&crc, &value) == CLAB_STATUS_OK && value == UINT32_C(0xcbf43926));
    uint32_t old = crc.state;
    CHECK(clab_crc32_update(&crc, NULL, 1) == CLAB_STATUS_INVALID_ARGUMENT && crc.state == old);
    CHECK(clab_crc32_update(&crc, NULL, 0) == CLAB_STATUS_OK && crc.state == old);
    CHECK(clab_crc32_init(NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_crc32_final(NULL, &value) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_crc32_final(&crc, NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    return 0;
}
