#ifndef CLAB_TRACE_H
#define CLAB_TRACE_H
#include "compression_lab/canonical_codes.h"
#include "compression_lab/huffman_tree.h"
#include "compression_lab/min_heap.h"
#include <stdbool.h>
/* Callbacks are synchronous. All pointers in an event expire on return.
 * The caller owns the context and must not mutate the codec or reenter it.
 * Events are provisional until the codec succeeds. The context and buffers must
 * remain valid and disjoint for the call. Do not mutate the trace or codec in
 * the callback. A NULL trace or callback disables tracing. Limit counts
 * delivered events, and truncated becomes sticky on the first omitted event.
 * Initialize delivered to zero and truncated to false before the first call.
 * Truncation does not change codec results. Decode output remains provisional
 * until CRC and all other validation succeed. */
typedef struct clab_decode_node {
  int16_t child[2];
  int16_t symbol;
} clab_decode_node_t;
typedef enum {
  CLAB_EVENT_HISTOGRAM,
  CLAB_EVENT_HEAP,
  CLAB_EVENT_MERGE,
  CLAB_EVENT_TREE,
  CLAB_EVENT_LENGTHS,
  CLAB_EVENT_CODES,
  CLAB_EVENT_WRITE,
  CLAB_EVENT_PACKED,
  CLAB_EVENT_TRIE,
  CLAB_EVENT_READ,
  CLAB_EVENT_CRC
} clab_event_kind_t;
typedef struct clab_event {
  size_t id;
  clab_event_kind_t kind;
  union {
    const clab_histogram_t *histogram;
    struct {
      const clab_heap_entry_t *entries;
      size_t count;
    } heap;
    struct {
      clab_heap_entry_t left, right, parent;
      size_t count;
    } merge;
    const clab_huffman_tree_t *tree;
    const uint8_t *lengths;
    const clab_canonical_code_t *codes;
    struct {
      size_t index, begin, end;
      uint8_t symbol;
    } write;
    struct {
      const uint8_t *payload;
      size_t bytes, container_bytes;
      uint64_t bits;
      uint32_t crc;
    } packed;
    struct {
      const clab_decode_node_t *nodes;
      size_t count;
    } trie;
    struct {
      size_t index, leaf, begin, end;
    } read;
    struct {
      uint32_t declared, computed;
    } crc;
  } data;
} clab_event_t;
typedef void (*clab_observe_fn)(void *, const clab_event_t *);
typedef struct clab_trace {
  clab_observe_fn observe;
  void *context;
  size_t limit, delivered;
  bool truncated;
} clab_trace_t;
static inline bool clab_trace_ready(clab_trace_t *t) {
  if (!t || !t->observe)
    return false;
  if (t->delivered >= t->limit) {
    t->truncated = true;
    return false;
  }
  return true;
}
static inline void clab_trace_emit(clab_trace_t *t, clab_event_t *e) {
  e->id = t->delivered++;
  t->observe(t->context, e);
}
clab_status_t clab_huffman_tree_build_traced(const clab_histogram_t *,
                                             clab_huffman_tree_t *,
                                             clab_trace_t *);
clab_status_t clab_huffman_encode_traced(const uint8_t *, size_t, uint64_t,
                                         size_t, uint8_t *, size_t, uint8_t *,
                                         size_t, size_t *, clab_trace_t *);
clab_status_t clab_huffman_decode_traced(const uint8_t *, size_t, size_t,
                                         uint64_t, uint8_t *, size_t, uint8_t *,
                                         size_t, size_t *, clab_trace_t *);
#endif
