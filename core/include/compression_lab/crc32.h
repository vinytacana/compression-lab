#ifndef COMPRESSION_LAB_CRC32_H
#define COMPRESSION_LAB_CRC32_H
#include "compression_lab/status.h"
#include <stddef.h>
#include <stdint.h>
/* CRC-32/ISO-HDLC. Initialize state to 0xffffffff; finalize XORs that value.
 * Update permits NULL data only for length zero and preserves state on error.
 * State, data and result objects must not overlap. No allocation; O(length) time. */
typedef struct clab_crc32 {
    uint32_t state;
} clab_crc32_t;
clab_status_t clab_crc32_init(clab_crc32_t *crc);
clab_status_t clab_crc32_update(clab_crc32_t *crc, const uint8_t *data, size_t length);
clab_status_t clab_crc32_final(const clab_crc32_t *crc, uint32_t *result);
#endif
