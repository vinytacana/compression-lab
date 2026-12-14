#ifndef COMPRESSION_LAB_HUFFMAN_ENCODER_H
#define COMPRESSION_LAB_HUFFMAN_ENCODER_H
#include "compression_lab/status.h"
#include <stddef.h>
#include <stdint.h>
/* The input, output, workspace and scalar output objects must be disjoint.
 * Input must remain unchanged throughout a call. NULL input is valid only for
 * zero length; NULL workspace only for zero capacity. Output pointers required.
 * Limits cap uncompressed and complete container bytes respectively. Measure
 * returns exact container and payload workspace byte counts. On failure output
 * and output sizes are unchanged; workspace may be modified. No allocation or
 * I/O. Time O(input bytes + payload bits + fixed alphabet work); bounded stack.
 */
clab_status_t clab_huffman_encode_measure(const uint8_t *input, size_t length, uint64_t max_input,
                                          size_t max_container, size_t *container_bytes,
                                          size_t *workspace_bytes);
clab_status_t clab_huffman_encode(const uint8_t *input, size_t length, uint64_t max_input,
                                  size_t max_container, uint8_t *workspace,
                                  size_t workspace_capacity, uint8_t *output,
                                  size_t output_capacity, size_t *written);
#endif
