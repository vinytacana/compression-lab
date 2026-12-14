#ifndef COMPRESSION_LAB_HUFFMAN_TREE_H
#define COMPRESSION_LAB_HUFFMAN_TREE_H

#include <stddef.h>
#include <stdint.h>
#include "compression_lab/histogram.h"

#define CLAB_HUFFMAN_MAX_NODES 511
#define CLAB_HUFFMAN_INVALID_NODE UINT16_MAX

typedef struct clab_huffman_node {
    uint64_t weight;
    uint64_t creation_id;
    uint16_t left;
    uint16_t right;
    uint8_t min_symbol;
} clab_huffman_node_t;

typedef struct clab_huffman_tree {
    clab_huffman_node_t nodes[CLAB_HUFFMAN_MAX_NODES];
    size_t node_count;
    size_t merge_count;
    uint16_t root;
} clab_huffman_tree_t;

/*
 * Builds a caller-owned tree without allocation. Leaf nodes have invalid
 * children and min_symbol identifies the byte. IDs are array indices and
 * creation IDs are sequential. Empty input has an invalid root. Singleton
 * input has one leaf root. Histogram counts, total and distinct must agree.
 * Invalid arguments or histogram return INVALID_ARGUMENT; checked weight
 * overflow returns RESOURCE_LIMIT. Failure leaves output unchanged.
 * Input and output storage must not overlap.
 * O(256 + k log k) time, O(256) auxiliary space for k symbols.
 */
clab_status_t clab_huffman_tree_build(const clab_histogram_t *histogram,
                                      clab_huffman_tree_t *out);

#endif
