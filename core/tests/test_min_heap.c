#include "compression_lab/min_heap.h"
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static int compare(clab_heap_entry_t a, clab_heap_entry_t b)
{
    if (a.weight != b.weight) return a.weight < b.weight ? -1 : 1;
    if (a.min_symbol != b.min_symbol) return a.min_symbol < b.min_symbol ? -1 : 1;
    if (a.creation_id != b.creation_id) return a.creation_id < b.creation_id ? -1 : 1;
    return 0;
}

static int valid(const clab_min_heap_t *heap)
{
    for (size_t i = 1; i < heap->count; ++i)
        if (compare(heap->entries[(i - 1) / 2], heap->entries[i]) > 0) return 0;
    return 1;
}

int main(void)
{
    clab_min_heap_t heap, snapshot;
    clab_heap_entry_t out = {99, 99, 99, 99};
    clab_heap_entry_t reference[256];
    size_t n = 0, size = 99;
    bool empty = false;
    uint32_t seed = 1234567;
    CHECK(clab_min_heap_init(NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_min_heap_init(&heap) == CLAB_STATUS_OK);
    CHECK(clab_min_heap_empty(&heap, &empty) == CLAB_STATUS_OK && empty);
    CHECK(clab_min_heap_size(&heap, &size) == CLAB_STATUS_OK && size == 0);
    CHECK(clab_min_heap_peek(&heap, &out) == CLAB_STATUS_RESOURCE_LIMIT && out.weight == 99);
    CHECK(clab_min_heap_extract(&heap, &out) == CLAB_STATUS_RESOURCE_LIMIT && out.weight == 99);
    CHECK(clab_min_heap_peek(NULL, &out) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_min_heap_extract(&heap, NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_min_heap_size(NULL, &size) == CLAB_STATUS_INVALID_ARGUMENT && size == 0);
    CHECK(clab_min_heap_empty(NULL, &empty) == CLAB_STATUS_INVALID_ARGUMENT && empty);
    CHECK(clab_min_heap_push(NULL, out) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_min_heap_peek(&heap, NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_min_heap_size(&heap, NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_min_heap_empty(&heap, NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_min_heap_reset(NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_min_heap_push(&heap, (clab_heap_entry_t){5, 2, 0, 3}) == CLAB_STATUS_OK);
    CHECK(clab_min_heap_push(&heap, (clab_heap_entry_t){5, 1, 9, 2}) == CLAB_STATUS_OK);
    CHECK(clab_min_heap_push(&heap, (clab_heap_entry_t){5, 1, 2, 1}) == CLAB_STATUS_OK);
    CHECK(clab_min_heap_push(&heap, (clab_heap_entry_t){0, 255, UINT64_MAX, 0}) == CLAB_STATUS_OK);
    for (uint16_t i = 0; i < 4; ++i) {
        CHECK(clab_min_heap_extract(&heap, &out) == CLAB_STATUS_OK && out.node_id == i);
        CHECK(valid(&heap));
    }
    for (size_t round = 0; round < 3; ++round) {
        CHECK(clab_min_heap_reset(&heap) == CLAB_STATUS_OK);
        for (size_t i = 0; i < 256; ++i) {
            size_t value = round == 0 ? i : (round == 1 ? 255 - i : (i * 137) % 256);
            clab_heap_entry_t e = {(uint64_t)value, (uint8_t)value, (uint64_t)value, (uint16_t)value};
            CHECK(clab_min_heap_push(&heap, e) == CLAB_STATUS_OK && valid(&heap));
        }
        snapshot = heap;
        CHECK(clab_min_heap_push(&heap, out) == CLAB_STATUS_RESOURCE_LIMIT);
        CHECK(heap.count == snapshot.count);
        for (size_t i = 0; i < 256; ++i) CHECK(compare(heap.entries[i], snapshot.entries[i]) == 0 && heap.entries[i].node_id == snapshot.entries[i].node_id);
        for (size_t i = 0; i < 256; ++i) {
            CHECK(clab_min_heap_extract(&heap, &out) == CLAB_STATUS_OK && valid(&heap));
            CHECK(out.weight == i);
        }
    }
    CHECK(clab_min_heap_reset(&heap) == CLAB_STATUS_OK);
    for (size_t step = 0; step < 2000; ++step) {
        seed = seed * 1664525U + 1013904223U;
        if (n == 0 || (n < 256 && (seed & 3U) != 0)) {
            clab_heap_entry_t e = {step % 11 == 0 ? UINT64_MAX : (seed >> 24) % 5,
                                    (uint8_t)((seed >> 16) % 4), step, (uint16_t)step};
            size_t pos = n;
            while (pos > 0 && compare(e, reference[pos - 1]) < 0) {
                reference[pos] = reference[pos - 1];
                --pos;
            }
            reference[pos] = e;
            ++n;
            CHECK(clab_min_heap_push(&heap, e) == CLAB_STATUS_OK);
        } else {
            CHECK(clab_min_heap_peek(&heap, &out) == CLAB_STATUS_OK && compare(out, reference[0]) == 0);
            CHECK(clab_min_heap_extract(&heap, &out) == CLAB_STATUS_OK && out.node_id == reference[0].node_id);
            --n;
            for (size_t i = 0; i < n; ++i) reference[i] = reference[i + 1];
        }
        CHECK(valid(&heap) && heap.count == n);
    }
    while (n > 0) {
        CHECK(clab_min_heap_extract(&heap, &out) == CLAB_STATUS_OK && out.node_id == reference[0].node_id);
        --n;
        for (size_t i = 0; i < n; ++i) reference[i] = reference[i + 1];
        CHECK(valid(&heap));
    }
    CHECK(clab_min_heap_reset(&heap) == CLAB_STATUS_OK);
    CHECK(clab_min_heap_push(&heap, (clab_heap_entry_t){UINT64_MAX, 255, UINT64_MAX, 1}) == CLAB_STATUS_OK);
    CHECK(clab_min_heap_extract(&heap, &out) == CLAB_STATUS_OK && out.node_id == 1);
    return 0;
}
