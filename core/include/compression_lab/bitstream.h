#ifndef COMPRESSION_LAB_BITSTREAM_H
#define COMPRESSION_LAB_BITSTREAM_H

#include <stddef.h>
#include <stdint.h>
#include "compression_lab/status.h"

typedef struct clab_bit_writer {
    uint8_t *buffer;
    size_t capacity;
    size_t bits;
} clab_bit_writer_t;

typedef struct clab_bit_reader {
    const uint8_t *buffer;
    size_t capacity;
    size_t bits;
    size_t position;
} clab_bit_reader_t;

/*
 * Caller owns buffers and initializes cursors before use. A null buffer is
 * permitted only for zero capacity. Capacity must fit SIZE_MAX/8 bytes.
 * Input/output buffers and cursor objects must not overlap. Sequence buffers
 * hold 32 bytes, left-aligned MSB-first, with bit counts 0..255.
 * Writer starts empty; every newly used byte is cleared and its unused low
 * bits remain zero. Finish reports bit and byte lengths and is repeatable.
 * Reader's logical bits cannot exceed physical capacity; padding is not read.
 * Empty streams and zero-bit sequences are valid. Zero-bit sequence calls
 * still require a non-null sequence buffer. Read sequence clears unused bits.
 * Null/invalid arguments return INVALID_ARGUMENT, insufficient capacity or
 * logical input returns RESOURCE_LIMIT. Failed operations preserve cursors,
 * data and output arguments. Fields are read-only to callers.
 * Single bits and finish take O(1); sequences take O(bit count), no allocation.
 */
clab_status_t clab_bit_writer_init(clab_bit_writer_t *writer, uint8_t *buffer, size_t capacity);
clab_status_t clab_bit_writer_bit(clab_bit_writer_t *writer, unsigned bit);
clab_status_t clab_bit_writer_sequence(clab_bit_writer_t *writer, const uint8_t bytes[32], unsigned bits);
clab_status_t clab_bit_writer_finish(const clab_bit_writer_t *writer, size_t *bits, size_t *bytes);
clab_status_t clab_bit_reader_init(clab_bit_reader_t *reader, const uint8_t *buffer, size_t capacity, size_t bits);
clab_status_t clab_bit_reader_bit(clab_bit_reader_t *reader, unsigned *bit);
clab_status_t clab_bit_reader_sequence(clab_bit_reader_t *reader, uint8_t bytes[32], unsigned bits);

#endif
