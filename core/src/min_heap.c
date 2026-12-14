#include "compression_lab/min_heap.h"

static bool less(clab_heap_entry_t a, clab_heap_entry_t b)
{
    if (a.weight != b.weight) return a.weight < b.weight;
    if (a.min_symbol != b.min_symbol) return a.min_symbol < b.min_symbol;
    return a.creation_id < b.creation_id;
}

clab_status_t clab_min_heap_reset(clab_min_heap_t *heap)
{
    if (heap == NULL) return CLAB_STATUS_INVALID_ARGUMENT;
    heap->count = 0;
    return CLAB_STATUS_OK;
}

clab_status_t clab_min_heap_init(clab_min_heap_t *heap)
{
    return clab_min_heap_reset(heap);
}

clab_status_t clab_min_heap_push(clab_min_heap_t *heap, clab_heap_entry_t entry)
{
    if (heap == NULL) return CLAB_STATUS_INVALID_ARGUMENT;
    if (heap->count == CLAB_MIN_HEAP_CAPACITY) return CLAB_STATUS_RESOURCE_LIMIT;
    size_t index = heap->count++;
    while (index > 0) {
        size_t parent = (index - 1) / 2;
        if (!less(entry, heap->entries[parent])) break;
        heap->entries[index] = heap->entries[parent];
        index = parent;
    }
    heap->entries[index] = entry;
    return CLAB_STATUS_OK;
}

clab_status_t clab_min_heap_peek(const clab_min_heap_t *heap, clab_heap_entry_t *out)
{
    if (heap == NULL || out == NULL) return CLAB_STATUS_INVALID_ARGUMENT;
    if (heap->count == 0) return CLAB_STATUS_RESOURCE_LIMIT;
    *out = heap->entries[0];
    return CLAB_STATUS_OK;
}

clab_status_t clab_min_heap_extract(clab_min_heap_t *heap, clab_heap_entry_t *out)
{
    if (heap == NULL || out == NULL) return CLAB_STATUS_INVALID_ARGUMENT;
    if (heap->count == 0) return CLAB_STATUS_RESOURCE_LIMIT;
    *out = heap->entries[0];
    --heap->count;
    if (heap->count == 0) return CLAB_STATUS_OK;
    clab_heap_entry_t last = heap->entries[heap->count];
    size_t index = 0;
    while (index * 2 + 1 < heap->count) {
        size_t child = index * 2 + 1;
        if (child + 1 < heap->count && less(heap->entries[child + 1], heap->entries[child])) ++child;
        if (!less(heap->entries[child], last)) break;
        heap->entries[index] = heap->entries[child];
        index = child;
    }
    heap->entries[index] = last;
    return CLAB_STATUS_OK;
}

clab_status_t clab_min_heap_size(const clab_min_heap_t *heap, size_t *out)
{
    if (heap == NULL || out == NULL) return CLAB_STATUS_INVALID_ARGUMENT;
    *out = heap->count;
    return CLAB_STATUS_OK;
}

clab_status_t clab_min_heap_empty(const clab_min_heap_t *heap, bool *out)
{
    if (heap == NULL || out == NULL) return CLAB_STATUS_INVALID_ARGUMENT;
    *out = heap->count == 0;
    return CLAB_STATUS_OK;
}
