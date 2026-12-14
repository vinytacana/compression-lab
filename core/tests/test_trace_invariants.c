#include "../src/trace.h"
#include "compression_lab/huf1.h"
#include "compression_lab/huffman_decoder.h"
#include "compression_lab/huffman_encoder.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                  \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)
typedef struct {
  const uint8_t *input;
  size_t n, events, queue_n, writes, reads;
  uint64_t frequencies[256];
  clab_heap_entry_t queue[256];
  clab_huffman_tree_t tree;
  uint8_t lengths[256];
  clab_canonical_code_t codes[256];
  clab_decode_node_t trie[511];
  size_t trie_n;
  uint8_t payload[8192];
  size_t bits;
  unsigned kinds[11];
  int crc_seen;
} context;
static int less(clab_heap_entry_t a, clab_heap_entry_t b) {
  if (a.weight != b.weight)
    return a.weight < b.weight;
  if (a.min_symbol != b.min_symbol)
    return a.min_symbol < b.min_symbol;
  return a.creation_id < b.creation_id;
}
static void same_entry(clab_heap_entry_t a, clab_heap_entry_t b) {
  CHECK(a.weight == b.weight && a.min_symbol == b.min_symbol &&
        a.creation_id == b.creation_id && a.node_id == b.node_id);
}
static clab_heap_entry_t take(context *c) {
  CHECK(c->queue_n);
  size_t best = 0;
  for (size_t i = 1; i < c->queue_n; i++)
    if (less(c->queue[i], c->queue[best]))
      best = i;
  clab_heap_entry_t e = c->queue[best];
  c->queue[best] = c->queue[--c->queue_n];
  return e;
}
static unsigned bit(const uint8_t *p, size_t i) {
  return ((unsigned)p[i / 8] >> (7u - (unsigned)(i % 8))) & 1u;
}
static void observer(void *arg, const clab_event_t *e) {
  context *c = arg;
  CHECK(e->id == c->events++);
  CHECK((unsigned)e->kind < 11);
  c->kinds[e->kind]++;
  switch (e->kind) {
  case CLAB_EVENT_HISTOGRAM: {
    const clab_histogram_t *h = e->data.histogram;
    size_t distinct = 0;
    for (size_t i = 0; i < c->n; i++)
      c->frequencies[c->input[i]]++;
    for (size_t i = 0; i < 256; i++) {
      CHECK(h->frequencies[i] == c->frequencies[i]);
      if (c->frequencies[i])
        distinct++;
    }
    CHECK(h->total == c->n && h->distinct == distinct);
    break;
  }
  case CLAB_EVENT_HEAP:
    CHECK(e->data.heap.count <= 256);
    c->queue_n = e->data.heap.count;
    for (size_t i = 0; i < c->queue_n; i++) {
      clab_heap_entry_t v = e->data.heap.entries[i];
      CHECK(v.weight == c->frequencies[v.min_symbol]);
      CHECK(v.node_id == v.creation_id);
      if (i)
        CHECK(!less(v, e->data.heap.entries[(i - 1) / 2]));
      c->queue[i] = v;
    }
    break;
  case CLAB_EVENT_MERGE: {
    clab_heap_entry_t a = take(c), b = take(c), p = e->data.merge.parent;
    same_entry(a, e->data.merge.left);
    same_entry(b, e->data.merge.right);
    CHECK(p.weight == a.weight + b.weight);
    CHECK(p.min_symbol ==
          (a.min_symbol < b.min_symbol ? a.min_symbol : b.min_symbol));
    CHECK(p.creation_id == p.node_id);
    c->queue[c->queue_n++] = p;
    CHECK(c->queue_n == e->data.merge.count);
    break;
  }
  case CLAB_EVENT_TREE:
    c->tree = *e->data.tree;
    CHECK(c->tree.node_count == (c->n ? 2 * c->tree.merge_count + 1 : 0));
    if (c->n) {
      CHECK(c->queue_n == 1);
      CHECK(c->tree.root == c->queue[0].node_id);
      CHECK(c->tree.nodes[c->tree.root].weight == c->n);
    } else
      CHECK(c->tree.root == CLAB_HUFFMAN_INVALID_NODE);
    for (size_t i = 0; i < c->tree.node_count; i++) {
      const clab_huffman_node_t *v = &c->tree.nodes[i];
      CHECK(v->creation_id == i);
      if (v->left != CLAB_HUFFMAN_INVALID_NODE) {
        CHECK(v->right < i && v->left < i);
        CHECK(v->weight ==
              c->tree.nodes[v->left].weight + c->tree.nodes[v->right].weight);
      } else
        CHECK(v->right == CLAB_HUFFMAN_INVALID_NODE);
    }
    break;
  case CLAB_EVENT_LENGTHS:
    memcpy(c->lengths, e->data.lengths, 256);
    for (size_t i = 0; i < 256; i++)
      CHECK((c->lengths[i] != 0) == (c->frequencies[i] != 0));
    break;
  case CLAB_EVENT_CODES:
    memcpy(c->codes, e->data.codes, sizeof c->codes);
    for (size_t i = 0; i < 256; i++) {
      CHECK(c->codes[i].length == c->lengths[i]);
      for (size_t j = c->lengths[i]; j < 256; j++)
        CHECK(!bit(c->codes[i].bytes, j));
    }
    break;
  case CLAB_EVENT_WRITE: {
    size_t i = c->writes++;
    CHECK(e->data.write.index == i && i < c->n);
    CHECK(e->data.write.symbol == c->input[i]);
    CHECK(e->data.write.begin == c->bits);
    c->bits += c->lengths[c->input[i]];
    CHECK(e->data.write.end == c->bits);
    break;
  }
  case CLAB_EVENT_PACKED:
    CHECK(e->data.packed.bits == c->bits &&
          e->data.packed.bytes == (c->bits + 7) / 8);
    CHECK(e->data.packed.container_bytes ==
          28 + 2 * (c->tree.merge_count + (c->n ? 1 : 0)) +
              e->data.packed.bytes);
    CHECK(e->data.packed.bytes <= sizeof c->payload);
    if (e->data.packed.bytes)
      memcpy(c->payload, e->data.packed.payload, e->data.packed.bytes);
    for (size_t i = c->bits; i < e->data.packed.bytes * 8; i++)
      CHECK(!bit(c->payload, i));
    {
      size_t pos = 0;
      for (size_t i = 0; i < c->n; i++)
        for (size_t j = 0; j < c->lengths[c->input[i]]; j++)
          CHECK(bit(c->payload, pos++) == bit(c->codes[c->input[i]].bytes, j));
    }
    break;
  case CLAB_EVENT_TRIE:
    c->trie_n = e->data.trie.count;
    CHECK(c->trie_n <= 511);
    memcpy(c->trie, e->data.trie.nodes, c->trie_n * sizeof c->trie[0]);
    for (size_t i = 0; i < 256; i++)
      if (c->lengths[i]) {
        size_t node = 0;
        for (size_t j = 0; j < c->lengths[i]; j++) {
          int16_t next = c->trie[node].child[bit(c->codes[i].bytes, j)];
          CHECK(next >= 0 && (size_t)next < c->trie_n);
          node = (size_t)next;
        }
        CHECK(c->trie[node].symbol == (int16_t)i);
      }
    break;
  case CLAB_EVENT_READ: {
    size_t i = c->reads++, start = e->data.read.begin, end = e->data.read.end,
           node = 0;
    CHECK(e->data.read.index == i && i < c->n);
    CHECK(end - start == c->lengths[c->input[i]] && end <= c->bits);
    for (size_t j = start; j < end; j++) {
      int16_t next = c->trie[node].child[bit(c->payload, j)];
      CHECK(next >= 0 && (size_t)next < c->trie_n);
      node = (size_t)next;
    }
    CHECK(node == e->data.read.leaf &&
          c->trie[node].symbol == (int16_t)c->input[i]);
    break;
  }
  case CLAB_EVENT_CRC:
    CHECK(e->data.crc.declared == e->data.crc.computed);
    c->crc_seen = 1;
    break;
  }
}
static void encode(const uint8_t *input, size_t n, context *c, clab_trace_t *t,
                   uint8_t *container, size_t *written) {
  uint8_t workspace[8192];
  c->input = input;
  c->n = n;
  CHECK(clab_huffman_encode_traced(input, n, 8192, 16384, workspace,
                                   sizeof workspace, container, 16384, written,
                                   t) == CLAB_STATUS_OK);
}
static void decode(const uint8_t *input, size_t n, context *c,
                   clab_trace_t *t) {
  uint8_t workspace[8192], output[8192];
  size_t written = 0;
  CHECK(clab_huffman_decode_traced(input, n, 16384, 8192, workspace,
                                   sizeof workspace, output, sizeof output,
                                   &written, t) == CLAB_STATUS_OK);
  CHECK(written == c->n && memcmp(output, c->input, written) == 0 &&
        c->crc_seen);
}
static void exercise(void) {
  const uint8_t a[] = {'A', 'A', 'B'}, b[] = {0, 27, 255, 0, 27, 65};
  uint8_t ca[16384], cb[16384];
  size_t na = 0, nb = 0;
  context x = {0}, y = {0};
  clab_trace_t tx = {observer, &x, 1000, 0, false},
               ty = {observer, &y, 1000, 0, false};
  encode(a, sizeof a, &x, &tx, ca, &na);
  encode(b, sizeof b, &y, &ty, cb, &nb);
  decode(ca, na, &x, &tx);
  decode(cb, nb, &y, &ty);
  CHECK(x.kinds[CLAB_EVENT_MERGE] == 1 && y.events > 0 && !tx.truncated &&
        !ty.truncated);
  CHECK(x.tree.nodes[x.tree.root].left != CLAB_HUFFMAN_INVALID_NODE);
  CHECK(x.tree.nodes[x.tree.nodes[x.tree.root].left].min_symbol == 'B');
  CHECK(bit(x.codes['A'].bytes, 0) == 0 && bit(x.codes['B'].bytes, 0) == 1);
  CHECK(x.trie[0].child[0] >= 0 && x.trie[x.trie[0].child[0]].symbol == 'A');
  for (size_t i = 0; i < 11; i++)
    CHECK(x.kinds[i] > 0 && y.kinds[i] > 0);
}
typedef struct {
  size_t events, reads, max_bits;
  int got_trie, got_crc;
} deep_context;
static void deep_observer(void *arg, const clab_event_t *e) {
  deep_context *c = arg;
  CHECK(e->id == c->events++);
  if (e->kind == CLAB_EVENT_TRIE) {
    CHECK(e->data.trie.count == 511);
    c->got_trie = 1;
  }
  if (e->kind == CLAB_EVENT_READ) {
    CHECK(e->data.read.index == c->reads++);
    size_t n = e->data.read.end - e->data.read.begin;
    if (n > c->max_bits)
      c->max_bits = n;
  }
  if (e->kind == CLAB_EVENT_CRC) {
    CHECK(e->data.crc.declared == 0x29058c73u &&
          e->data.crc.computed == 0x29058c73u);
    c->got_crc = 1;
  }
}
static void deep(void) {
  clab_huf1_metadata_t m = {0};
  m.original_size = 256;
  m.crc32 = 0x29058c73u;
  uint8_t payload[8192] = {0}, container[16384], workspace[256], output[256];
  size_t pos = 0, written = 0, decoded = 0;
  for (size_t symbol = 0; symbol < 256; symbol++) {
    size_t len = symbol < 254 ? symbol + 1 : 255;
    m.lengths[symbol] = (uint8_t)len;
    for (size_t j = 0; j < len; j++) {
      if (j + 1 < len || symbol == 255)
        payload[pos / 8] |= (uint8_t)(1u << (7u - (unsigned)(pos % 8)));
      pos++;
    }
  }
  m.payload_bits = pos;
  CHECK(clab_huf1_serialize(&m, payload, (pos + 7) / 8, 256, container,
                            sizeof container, &written) == CLAB_STATUS_OK);
  deep_context c = {0};
  clab_trace_t t = {deep_observer, &c, 1000, 0, false};
  CHECK(clab_huffman_decode_traced(container, written, sizeof container, 256,
                                   workspace, sizeof workspace, output,
                                   sizeof output, &decoded,
                                   &t) == CLAB_STATUS_OK);
  CHECK(decoded == 256 && c.reads == 256 && c.max_bits == 255 && c.got_crc &&
        c.got_trie && !t.truncated);
  for (size_t i = 0; i < 256; i++)
    CHECK(output[i] == (uint8_t)i);
}
int main(void) {
  exercise();
  deep();
  return 0;
}
