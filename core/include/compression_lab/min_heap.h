#ifndef COMPRESSION_LAB_MIN_HEAP_H
#define COMPRESSION_LAB_MIN_HEAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "compression_lab/status.h"

#define CLAB_MIN_HEAP_CAPACITY 256

/* Entries are copied by value. node_id identifies a caller-owned node. */
typedef struct clab_heap_entry {
    uint64_t weight;
    uint8_t min_symbol;
    uint64_t creation_id;
    uint16_t node_id;
} clab_heap_entry_t;

typedef struct clab_min_heap {
    clab_heap_entry_t entries[CLAB_MIN_HEAP_CAPACITY];
    size_t count;
} clab_min_heap_t;

/* Initialize before use. Fields are read-only to callers. */
clab_status_t clab_min_heap_init(clab_min_heap_t *heap);
clab_status_t clab_min_heap_reset(clab_min_heap_t *heap);
/* push and extract are O(log N); peek, size and empty are O(1).
 * Null arguments return INVALID_ARGUMENT. A full push returns RESOURCE_LIMIT.
 * Peek/extract on an empty heap return RESOURCE_LIMIT. Failure changes neither
 * heap nor output. Output must not point inside the heap. Equal keys have
 * unspecified relative order; creation IDs should be unique for Huffman nodes.
 */
clab_status_t clab_min_heap_push(clab_min_heap_t *heap, clab_heap_entry_t entry);
clab_status_t clab_min_heap_peek(const clab_min_heap_t *heap, clab_heap_entry_t *out);
clab_status_t clab_min_heap_extract(clab_min_heap_t *heap, clab_heap_entry_t *out);
clab_status_t clab_min_heap_size(const clab_min_heap_t *heap, size_t *out);
clab_status_t clab_min_heap_empty(const clab_min_heap_t *heap, bool *out);

#endif
