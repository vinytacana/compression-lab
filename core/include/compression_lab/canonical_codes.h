#ifndef COMPRESSION_LAB_CANONICAL_CODES_H
#define COMPRESSION_LAB_CANONICAL_CODES_H

#include <stdint.h>
#include "compression_lab/status.h"

typedef struct clab_canonical_code {
    uint8_t length;
    uint8_t bytes[32];
} clab_canonical_code_t;

/*
 * Caller owns both arrays; they must not overlap. Input zero means absent.
 * Output codes are left-aligned MSB-first: bit j is bytes[j/8] bit 7-j%8.
 * Unused bits and absent entries are zero. Empty input is valid; singleton
 * requires length 1. Other tables must be complete and not oversubscribed.
 * Null returns INVALID_ARGUMENT, malformed lengths return MALFORMED_INPUT.
 * Failure leaves output unchanged. O(256*256 + 256*255*32) time and fixed
 * bounded auxiliary storage. No initialization of output is required.
 */
clab_status_t clab_canonical_codes(const uint8_t lengths[256],
                                   clab_canonical_code_t output[256]);
#endif
