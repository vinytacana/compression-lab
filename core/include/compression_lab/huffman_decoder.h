#ifndef COMPRESSION_LAB_HUFFMAN_DECODER_H
#define COMPRESSION_LAB_HUFFMAN_DECODER_H
#include "compression_lab/status.h"
#include <stddef.h>
#include <stdint.h>
/* Measure validates container structure only and reports the declared output
 * size and equal workspace requirement. Integrity is established by decode.
 * Input must be non-null and stable. Input, workspace, output, and scalar
 * outputs must be disjoint. NULL workspace/output requires zero capacity.
 * Failed calls preserve output and scalar results; workspace may be changed.
 * Limits cap container and decoded byte counts. No allocation or I/O. Decode
 * uses N bytes of caller workspace and a bounded trie of at most 511 nodes;
 * it runs in O(payload bits + N + fixed alphabet work). Invalid arguments
 * return INVALID_ARGUMENT, malformed data returns MALFORMED_INPUT, and
 * capacity or limit violations return RESOURCE_LIMIT. CRC detects corruption,
 * not authenticity. */
clab_status_t clab_huffman_decode_measure(const uint8_t *input, size_t input_size, size_t max_input,
                                          uint64_t max_output, size_t *output_bytes,
                                          size_t *workspace_bytes);
clab_status_t clab_huffman_decode(const uint8_t *input, size_t input_size, size_t max_input,
                                  uint64_t max_output, uint8_t *workspace,
                                  size_t workspace_capacity, uint8_t *output,
                                  size_t output_capacity, size_t *written);
#endif
