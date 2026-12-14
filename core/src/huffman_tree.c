#include "compression_lab/huffman_tree.h"
#include "compression_lab/min_heap.h"
#include "trace.h"

clab_status_t clab_huffman_tree_build_traced(const clab_histogram_t *histogram,
                                      clab_huffman_tree_t *out, clab_trace_t *trace)
{
    if (histogram == NULL || out == NULL) return CLAB_STATUS_INVALID_ARGUMENT;

    uint64_t total = 0;
    size_t distinct = 0;
    for (size_t i = 0; i < 256; ++i) {
        uint64_t count = histogram->frequencies[i];
        if (count > UINT64_MAX - total) return CLAB_STATUS_INVALID_ARGUMENT;
        total += count;
        if (count != 0) ++distinct;
    }
    if (total != histogram->total || distinct != histogram->distinct)
        return CLAB_STATUS_INVALID_ARGUMENT;

    clab_huffman_tree_t tree = {0};
    clab_min_heap_t heap;
    tree.root = CLAB_HUFFMAN_INVALID_NODE;
    clab_min_heap_init(&heap);

    for (size_t i = 0; i < 256; ++i) {
        if (histogram->frequencies[i] == 0) continue;
        uint16_t id = (uint16_t)tree.node_count++;
        tree.nodes[id] = (clab_huffman_node_t){
            histogram->frequencies[i], id, CLAB_HUFFMAN_INVALID_NODE,
            CLAB_HUFFMAN_INVALID_NODE, (uint8_t)i
        };
        clab_heap_entry_t entry = {tree.nodes[id].weight, (uint8_t)i, id, id};
        if (clab_min_heap_push(&heap, entry) != CLAB_STATUS_OK)
            return CLAB_STATUS_INTERNAL_ERROR;
    }
    if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_HEAP}; e.data.heap.entries = heap.entries; e.data.heap.count = heap.count; clab_trace_emit(trace, &e); }
    while (heap.count > 1) {
        clab_heap_entry_t left, right;
        if (clab_min_heap_extract(&heap, &left) != CLAB_STATUS_OK ||
            clab_min_heap_extract(&heap, &right) != CLAB_STATUS_OK)
            return CLAB_STATUS_INTERNAL_ERROR;
        if (right.weight > UINT64_MAX - left.weight) return CLAB_STATUS_RESOURCE_LIMIT;
        uint16_t id = (uint16_t)tree.node_count++;
        uint8_t minimum = left.min_symbol < right.min_symbol ? left.min_symbol : right.min_symbol;
        tree.nodes[id] = (clab_huffman_node_t){
            left.weight + right.weight, id, left.node_id, right.node_id, minimum
        };
        clab_heap_entry_t parent = {tree.nodes[id].weight, minimum, id, id};
        if (clab_min_heap_push(&heap, parent) != CLAB_STATUS_OK)
            return CLAB_STATUS_INTERNAL_ERROR;
        ++tree.merge_count;
        if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_MERGE}; e.data.merge.left = left; e.data.merge.right = right; e.data.merge.parent = parent; e.data.merge.count = heap.count; clab_trace_emit(trace, &e); }
    }
    if (heap.count != 0) {
        clab_heap_entry_t root;
        if (clab_min_heap_extract(&heap, &root) != CLAB_STATUS_OK)
            return CLAB_STATUS_INTERNAL_ERROR;
        tree.root = root.node_id;
    }
    *out = tree;
    return CLAB_STATUS_OK;
}

clab_status_t clab_huffman_tree_build(const clab_histogram_t *h, clab_huffman_tree_t *out) { return clab_huffman_tree_build_traced(h, out, NULL); }
