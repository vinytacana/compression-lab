#include "../src/trace.h"
#include "compression_lab/huffman_decoder.h"
#include "compression_lab/huffman_encoder.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "line %d: %s\n", __LINE__, #x);                          \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)
typedef struct {
  clab_event_kind_t kinds[1000];
  uint64_t hashes[1000];
  size_t count;
  size_t writes, reads, merges;
  int golden;
} sink_t;
static uint64_t mix(uint64_t h, uint64_t v) {
  return (h ^ v) * UINT64_C(1099511628211);
}
static uint64_t entry(uint64_t h, clab_heap_entry_t a) {
  h = mix(h, a.weight);
  h = mix(h, a.min_symbol);
  h = mix(h, a.creation_id);
  return mix(h, a.node_id);
}
static uint64_t fingerprint(const clab_event_t *e) {
  uint64_t h = mix(UINT64_C(1469598103934665603), (uint64_t)e->kind);
  switch (e->kind) {
  case CLAB_EVENT_HISTOGRAM:
    h = mix(h, e->data.histogram->total);
    h = mix(h, e->data.histogram->distinct);
    for (size_t i = 0; i < 256; i++)
      h = mix(h, e->data.histogram->frequencies[i]);
    break;
  case CLAB_EVENT_HEAP:
    h = mix(h, e->data.heap.count);
    for (size_t i = 0; i < e->data.heap.count; i++)
      h = entry(h, e->data.heap.entries[i]);
    break;
  case CLAB_EVENT_MERGE:
    h = entry(h, e->data.merge.left);
    h = entry(h, e->data.merge.right);
    h = entry(h, e->data.merge.parent);
    h = mix(h, e->data.merge.count);
    break;
  case CLAB_EVENT_TREE: {
    const clab_huffman_tree_t *t = e->data.tree;
    h = mix(h, t->node_count);
    h = mix(h, t->merge_count);
    h = mix(h, t->root);
    for (size_t i = 0; i < t->node_count; i++) {
      h = mix(h, t->nodes[i].weight);
      h = mix(h, t->nodes[i].creation_id);
      h = mix(h, t->nodes[i].left);
      h = mix(h, t->nodes[i].right);
      h = mix(h, t->nodes[i].min_symbol);
    }
    break;
  }
  case CLAB_EVENT_LENGTHS:
    for (size_t i = 0; i < 256; i++)
      h = mix(h, e->data.lengths[i]);
    break;
  case CLAB_EVENT_CODES:
    for (size_t i = 0; i < 256; i++) {
      h = mix(h, e->data.codes[i].length);
      for (size_t j = 0; j < 32; j++)
        h = mix(h, e->data.codes[i].bytes[j]);
    }
    break;
  case CLAB_EVENT_WRITE:
    h = mix(h, e->data.write.index);
    h = mix(h, e->data.write.begin);
    h = mix(h, e->data.write.end);
    h = mix(h, e->data.write.symbol);
    break;
  case CLAB_EVENT_PACKED:
    h = mix(h, e->data.packed.bytes);
    h = mix(h, e->data.packed.container_bytes);
    h = mix(h, e->data.packed.bits);
    h = mix(h, e->data.packed.crc);
    for (size_t i = 0; i < e->data.packed.bytes; i++)
      h = mix(h, e->data.packed.payload[i]);
    break;
  case CLAB_EVENT_TRIE:
    h = mix(h, e->data.trie.count);
    for (size_t i = 0; i < e->data.trie.count; i++) {
      h = mix(h, (uint16_t)e->data.trie.nodes[i].child[0]);
      h = mix(h, (uint16_t)e->data.trie.nodes[i].child[1]);
      h = mix(h, (uint16_t)e->data.trie.nodes[i].symbol);
    }
    break;
  case CLAB_EVENT_READ:
    h = mix(h, e->data.read.index);
    h = mix(h, e->data.read.leaf);
    h = mix(h, e->data.read.begin);
    h = mix(h, e->data.read.end);
    break;
  case CLAB_EVENT_CRC:
    h = mix(h, e->data.crc.declared);
    h = mix(h, e->data.crc.computed);
    break;
  }
  return h;
}
static void observe(void *ctx, const clab_event_t *e) {
  sink_t *s = ctx;
  CHECK(e->id == s->count);
  CHECK(s->count < 1000);
  s->kinds[s->count] = e->kind;
  s->hashes[s->count++] = fingerprint(e);
  if (s->golden && e->kind == CLAB_EVENT_HEAP) {
    const unsigned ids[] = {2, 3, 1, 0, 4};
    CHECK(e->data.heap.count == 5);
    for (size_t i = 0; i < 5; i++)
      CHECK(e->data.heap.entries[i].node_id == ids[i]);
  }
  if (s->golden && e->kind == CLAB_EVENT_MERGE) {
    const unsigned left[] = {2, 1, 4, 0}, right[] = {3, 5, 6, 7};
    CHECK(s->merges < 4);
    CHECK(e->data.merge.left.node_id == left[s->merges]);
    CHECK(e->data.merge.right.node_id == right[s->merges]);
    CHECK(e->data.merge.parent.node_id == 5 + s->merges);
  }
  if (s->golden &&
      (e->kind == CLAB_EVENT_WRITE || e->kind == CLAB_EVENT_READ)) {
    const size_t ends[] = {1, 4, 6, 7, 11, 12, 16, 17, 20, 22, 23};
    size_t i = e->kind == CLAB_EVENT_WRITE ? s->writes : s->reads;
    CHECK(i < 11);
    CHECK((e->kind == CLAB_EVENT_WRITE ? e->data.write.end
                                       : e->data.read.end) == ends[i]);
  }
  if (e->kind == CLAB_EVENT_MERGE) {
    CHECK(e->data.merge.parent.weight ==
          e->data.merge.left.weight + e->data.merge.right.weight);
    s->merges++;
  }
  if (e->kind == CLAB_EVENT_WRITE) {
    CHECK(e->data.write.index == s->writes++);
    CHECK(e->data.write.end > e->data.write.begin);
  }
  if (e->kind == CLAB_EVENT_READ) {
    CHECK(e->data.read.index == s->reads++);
    CHECK(e->data.read.end > e->data.read.begin);
  }
  if (e->kind == CLAB_EVENT_PACKED && e->data.packed.bits == 23) {
    CHECK(e->data.packed.bytes == 3);
    CHECK(e->data.packed.container_bytes == 41);
    CHECK(e->data.packed.crc == 0x9ae96b5fU);
    CHECK(memcmp(e->data.packed.payload, "\x69\xcf\x68", 3) == 0);
  }
}
static void run(const uint8_t *input, size_t n) {
  uint8_t plain[4096], traced[4096], scratch[4096], result[512], workspace[512];
  size_t p = 0, t = 0, r = 0;
  CHECK(clab_huffman_encode(input, n, 512, 4096, scratch, sizeof scratch, plain,
                            sizeof plain, &p) == CLAB_STATUS_OK);
  sink_t full = {0};
  full.golden = n == 11 && memcmp(input, "ABRACADABRA", 11) == 0;
  clab_trace_t trace = {observe, &full, 1000, 0, false};
  CHECK(clab_huffman_encode_traced(input, n, 512, 4096, scratch, sizeof scratch,
                                   traced, sizeof traced, &t,
                                   &trace) == CLAB_STATUS_OK);
  CHECK(p == t && memcmp(plain, traced, p) == 0);
  CHECK(clab_huffman_decode_traced(traced, t, 4096, 512, workspace,
                                   sizeof workspace, result, sizeof result, &r,
                                   &trace) == CLAB_STATUS_OK);
  CHECK(r == n && memcmp(input, result, n) == 0);
  CHECK(full.writes == n && full.reads == n);
  CHECK(!trace.truncated);
  clab_trace_t silent = {NULL, NULL, 0, 0, false};
  CHECK(clab_huffman_encode_traced(input, n, 512, 4096, scratch, sizeof scratch,
                                   traced, sizeof traced, &t,
                                   &silent) == CLAB_STATUS_OK);
  CHECK(!silent.truncated && silent.delivered == 0 && t == p &&
        memcmp(plain, traced, p) == 0);
  if (n) {
    traced[24] ^= 1u;
    memset(result, 0xa5, sizeof result);
    r = 999;
    sink_t bad = {0};
    clab_trace_t tb = {observe, &bad, 1000, 0, false};
    CHECK(clab_huffman_decode_traced(traced, t, 4096, 512, workspace,
                                     sizeof workspace, result, sizeof result,
                                     &r, &tb) == CLAB_STATUS_MALFORMED_INPUT);
    CHECK(r == 999 && result[0] == 0xa5 &&
          bad.kinds[bad.count - 1] == CLAB_EVENT_CRC);
    traced[24] ^= 1u;
  }
  if (full.golden) {
    CHECK(full.count == 34 && full.merges == 4);
    CHECK(
        full.kinds[0] == CLAB_EVENT_HISTOGRAM &&
        full.kinds[1] == CLAB_EVENT_HEAP && full.kinds[6] == CLAB_EVENT_TREE &&
        full.kinds[7] == CLAB_EVENT_LENGTHS &&
        full.kinds[8] == CLAB_EVENT_CODES &&
        full.kinds[20] == CLAB_EVENT_PACKED &&
        full.kinds[21] == CLAB_EVENT_TRIE && full.kinds[33] == CLAB_EVENT_CRC);
  }
  for (size_t cap = 0; cap <= full.count + 1; ++cap) {
    sink_t short_sink = {0};
    clab_trace_t short_trace = {observe, &short_sink, cap, 0, false};
    CHECK(clab_huffman_encode_traced(input, n, 512, 4096, scratch,
                                     sizeof scratch, traced, sizeof traced, &t,
                                     &short_trace) == CLAB_STATUS_OK);
    CHECK(clab_huffman_decode_traced(traced, t, 4096, 512, workspace,
                                     sizeof workspace, result, sizeof result,
                                     &r, &short_trace) == CLAB_STATUS_OK);
    CHECK(short_sink.count == (cap < full.count ? cap : full.count));
    CHECK(short_trace.truncated == (cap < full.count));
    for (size_t i = 0; i < short_sink.count; i++)
      CHECK(short_sink.kinds[i] == full.kinds[i] &&
            short_sink.hashes[i] == full.hashes[i]);
    CHECK(t == p && memcmp(plain, traced, p) == 0);
  }
}
int main(void) {
  const uint8_t golden[] = "ABRACADABRA";
  run(golden, 11);
  run(golden, 0);
  run(golden, 1);
  uint8_t binary[256];
  for (size_t i = 0; i < 256; i++)
    binary[i] = (uint8_t)i;
  run(binary, 64);
  run(binary, 256);
  return 0;
}
