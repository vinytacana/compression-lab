#ifndef COMPRESSION_LAB_HUFFMAN_ENCODER_INTERNAL_H
#define COMPRESSION_LAB_HUFFMAN_ENCODER_INTERNAL_H
#include "compression_lab/status.h"
#include <stdint.h>
/* Internal helper with a fixed alphabet; on overflow leave the result intact. */
static inline clab_status_t clab_encoder_payload_bits(const uint64_t frequencies[256],
                                                      const uint8_t lengths[256],
                                                      uint64_t *result) {
    uint64_t bits = 0;
    for (unsigned i = 0; i < 256; ++i) {
        uint64_t f = frequencies[i], length = lengths[i];
        if (length && f > UINT64_MAX / length)
            return CLAB_STATUS_RESOURCE_LIMIT;
        uint64_t add = f * length;
        if (bits > UINT64_MAX - add)
            return CLAB_STATUS_RESOURCE_LIMIT;
        bits += add;
    }
    *result = bits;
    return CLAB_STATUS_OK;
}
#endif
