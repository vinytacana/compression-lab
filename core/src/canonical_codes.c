#include "compression_lab/canonical_codes.h"
#include <stddef.h>
#include <string.h>

clab_status_t clab_canonical_codes(const uint8_t lengths[256],
                                   clab_canonical_code_t output[256])
{
    if (lengths == NULL || output == NULL) return CLAB_STATUS_INVALID_ARGUMENT;
    unsigned counts[256] = {0}, total = 0;
    for (size_t i = 0; i < 256; ++i) {
        if (lengths[i] != 0) { ++counts[lengths[i]]; ++total; }
    }
    if (total == 1 && counts[1] != 1) return CLAB_STATUS_MALFORMED_INPUT;
    if (total > 1) {
        unsigned slots = 1, remaining = total;
        for (size_t depth = 1; depth <= 255; ++depth) {
            slots *= 2;
            if (counts[depth] > slots) return CLAB_STATUS_MALFORMED_INPUT;
            slots -= counts[depth];
            remaining -= counts[depth];
            if (slots > remaining) return CLAB_STATUS_MALFORMED_INPUT;
        }
        if (slots != 0) return CLAB_STATUS_MALFORMED_INPUT;
    }
    clab_canonical_code_t result[256] = {{0}};
    uint8_t number[32] = {0};
    unsigned previous = 0;
    int first = 1;
    for (unsigned length = 1; length <= 255; ++length) {
        for (unsigned symbol = 0; symbol < 256; ++symbol) {
            if (lengths[symbol] != length) continue;
            if (!first) {
                unsigned carry = 1;
                for (size_t i = 32; i > 0; --i) {
                    unsigned value = (unsigned)number[i - 1] + carry;
                    number[i - 1] = (uint8_t)value;
                    carry = value >> 8;
                }
                if (carry) return CLAB_STATUS_MALFORMED_INPUT;
                for (unsigned shift = previous; shift < length; ++shift) {
                    carry = 0;
                    for (size_t i = 32; i > 0; --i) {
                        unsigned value = ((unsigned)number[i - 1] << 1) | carry;
                        number[i - 1] = (uint8_t)value;
                        carry = value >> 8;
                    }
                    if (carry) return CLAB_STATUS_MALFORMED_INPUT;
                }
            }
            for (unsigned bit = length; bit < 256; ++bit)
                if ((number[31 - bit / 8] & (uint8_t)(1U << (bit % 8))) != 0)
                    return CLAB_STATUS_MALFORMED_INPUT;
            result[symbol].length = (uint8_t)length;
            for (unsigned bit = 0; bit < length; ++bit) {
                unsigned source = length - 1 - bit;
                if ((number[31 - source / 8] & (uint8_t)(1U << (source % 8))) != 0)
                    result[symbol].bytes[bit / 8] |= (uint8_t)(1U << (7 - bit % 8));
            }
            previous = length;
            first = 0;
        }
    }
    memcpy(output, result, sizeof(result));
    return CLAB_STATUS_OK;
}
