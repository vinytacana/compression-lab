#include "compression_lab/crc32.h"
clab_status_t clab_crc32_init(clab_crc32_t *crc) {
    if (!crc)
        return CLAB_STATUS_INVALID_ARGUMENT;
    crc->state = UINT32_C(0xffffffff);
    return CLAB_STATUS_OK;
}
clab_status_t clab_crc32_update(clab_crc32_t *crc, const uint8_t *data, size_t length) {
    if (!crc || (!data && length))
        return CLAB_STATUS_INVALID_ARGUMENT;
    uint32_t state = crc->state;
    for (size_t i = 0; i < length; ++i) {
        state ^= (uint32_t)data[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            uint32_t mask = UINT32_C(0) - (state & UINT32_C(1));
            state = (state >> 1) ^ (UINT32_C(0xedb88320) & mask);
        }
    }
    crc->state = state;
    return CLAB_STATUS_OK;
}
clab_status_t clab_crc32_final(const clab_crc32_t *crc, uint32_t *result) {
    if (!crc || !result)
        return CLAB_STATUS_INVALID_ARGUMENT;
    *result = crc->state ^ UINT32_C(0xffffffff);
    return CLAB_STATUS_OK;
}
