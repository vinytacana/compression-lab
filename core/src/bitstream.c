#include "compression_lab/bitstream.h"
#include <string.h>

clab_status_t clab_bit_writer_init(clab_bit_writer_t *w, uint8_t *buffer, size_t capacity)
{
    if (w == NULL || (buffer == NULL && capacity != 0) || capacity > SIZE_MAX / 8)
        return CLAB_STATUS_INVALID_ARGUMENT;
    *w = (clab_bit_writer_t){buffer, capacity, 0};
    return CLAB_STATUS_OK;
}

clab_status_t clab_bit_writer_sequence(clab_bit_writer_t *w, const uint8_t bytes[32], unsigned bits)
{
    if (w == NULL || bytes == NULL || bits > 255) return CLAB_STATUS_INVALID_ARGUMENT;
    if ((size_t)bits > w->capacity * 8 - w->bits) return CLAB_STATUS_RESOURCE_LIMIT;
    for (unsigned i = 0; i < bits; ++i) {
        size_t pos = w->bits++;
        if (pos % 8 == 0) w->buffer[pos / 8] = 0;
        unsigned bit = ((unsigned)bytes[i / 8] >> (7U - i % 8U)) & 1U;
        w->buffer[pos / 8] |= (uint8_t)(bit << (7U - (unsigned)(pos % 8)));
    }
    return CLAB_STATUS_OK;
}

clab_status_t clab_bit_writer_bit(clab_bit_writer_t *w, unsigned bit)
{
    if (bit > 1) return CLAB_STATUS_INVALID_ARGUMENT;
    uint8_t sequence[32] = {0};
    sequence[0] = (uint8_t)(bit << 7);
    return clab_bit_writer_sequence(w, sequence, 1);
}

clab_status_t clab_bit_writer_finish(const clab_bit_writer_t *w, size_t *bits, size_t *bytes)
{
    if (w == NULL || bits == NULL || bytes == NULL || bits == bytes) return CLAB_STATUS_INVALID_ARGUMENT;
    *bits = w->bits;
    *bytes = w->bits / 8 + (w->bits % 8 != 0 ? 1U : 0U);
    return CLAB_STATUS_OK;
}

clab_status_t clab_bit_reader_init(clab_bit_reader_t *r, const uint8_t *buffer, size_t capacity, size_t bits)
{
    if (r == NULL || (buffer == NULL && capacity != 0) || capacity > SIZE_MAX / 8 || bits > capacity * 8)
        return CLAB_STATUS_INVALID_ARGUMENT;
    *r = (clab_bit_reader_t){buffer, capacity, bits, 0};
    return CLAB_STATUS_OK;
}

clab_status_t clab_bit_reader_sequence(clab_bit_reader_t *r, uint8_t bytes[32], unsigned bits)
{
    if (r == NULL || bytes == NULL || bits > 255) return CLAB_STATUS_INVALID_ARGUMENT;
    if ((size_t)bits > r->bits - r->position) return CLAB_STATUS_RESOURCE_LIMIT;
    uint8_t result[32] = {0};
    for (unsigned i = 0; i < bits; ++i) {
        size_t pos = r->position + i;
        unsigned bit = ((unsigned)r->buffer[pos / 8] >> (7U - (unsigned)(pos % 8))) & 1U;
        result[i / 8] |= (uint8_t)(bit << (7U - i % 8U));
    }
    r->position += bits;
    memcpy(bytes, result, sizeof(result));
    return CLAB_STATUS_OK;
}

clab_status_t clab_bit_reader_bit(clab_bit_reader_t *r, unsigned *bit)
{
    if (r == NULL || bit == NULL) return CLAB_STATUS_INVALID_ARGUMENT;
    uint8_t result[32];
    clab_status_t status = clab_bit_reader_sequence(r, result, 1);
    if (status == CLAB_STATUS_OK) *bit = (unsigned)result[0] >> 7;
    return status;
}
