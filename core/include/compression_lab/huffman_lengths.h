#ifndef COMPRESSION_LAB_HUFFMAN_LENGTHS_H
#define COMPRESSION_LAB_HUFFMAN_LENGTHS_H

#include <stdint.h>
#include "compression_lab/huffman_tree.h"

/*
 * Derive lengths by structural depth. Empty trees require zero nodes and
 * merges and an invalid root. Nonempty trees must have a valid root, be full
 * binary trees with unique leaf symbols, no cycles, shared or unreachable
 * nodes, at most 511 nodes, consistent merge count, and depth at most 255.
 * A leaf has two invalid children and its min_symbol is its byte value.
 * Internal weights, creation IDs, and min_symbol are not validated.
 * Empty output is all zero; a singleton has length one.
 * Null arguments return INVALID_ARGUMENT; malformed trees return
 * MALFORMED_INPUT. Output remains unchanged on failure. Input and output
 * must not overlap. Time O(N + 256), bounded O(N) auxiliary space.
 */
clab_status_t clab_huffman_lengths(const clab_huffman_tree_t *tree,
                                  uint8_t lengths[256]);

#endif
