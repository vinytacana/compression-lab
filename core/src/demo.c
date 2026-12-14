#define _POSIX_C_SOURCE 200809L
#include "demo.h"
#include "compression_lab/huf1.h"
#include "trace.h"
#include <inttypes.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

typedef struct {
  clab_histogram_t histogram;
  clab_heap_entry_t heap[64];
  size_t heap_count;
  struct {
    clab_heap_entry_t left, right, parent;
  } merges[63];
  size_t merge_count;
  clab_huffman_tree_t tree;
  uint8_t lengths[256];
  clab_canonical_code_t codes[256];
  clab_decode_node_t trie[127];
  size_t trie_count;
  struct {
    size_t begin, end;
    uint8_t symbol;
  } writes[64];
  size_t write_count;
  struct {
    size_t begin, end;
  } reads[64];
  size_t read_count;
  int incomplete;
} lesson_t;
static void collect(void *ctx, const clab_event_t *e) {
  lesson_t *l = ctx;
  switch (e->kind) {
  case CLAB_EVENT_HISTOGRAM:
    l->histogram = *e->data.histogram;
    break;
  case CLAB_EVENT_HEAP:
    if (e->data.heap.count > 64) {
      l->incomplete = 1;
      break;
    }
    l->heap_count = e->data.heap.count;
    memcpy(l->heap, e->data.heap.entries, l->heap_count * sizeof l->heap[0]);
    break;
  case CLAB_EVENT_MERGE:
    if (l->merge_count >= 63) {
      l->incomplete = 1;
      break;
    }
    l->merges[l->merge_count].left = e->data.merge.left;
    l->merges[l->merge_count].right = e->data.merge.right;
    l->merges[l->merge_count++].parent = e->data.merge.parent;
    break;
  case CLAB_EVENT_TREE:
    l->tree = *e->data.tree;
    break;
  case CLAB_EVENT_LENGTHS:
    memcpy(l->lengths, e->data.lengths, 256);
    break;
  case CLAB_EVENT_CODES:
    memcpy(l->codes, e->data.codes, sizeof l->codes);
    break;
  case CLAB_EVENT_WRITE:
    if (l->write_count >= 64) {
      l->incomplete = 1;
      break;
    }
    l->writes[l->write_count].begin = e->data.write.begin;
    l->writes[l->write_count].end = e->data.write.end;
    l->writes[l->write_count++].symbol = e->data.write.symbol;
    break;
  case CLAB_EVENT_TRIE:
    if (e->data.trie.count > 127) {
      l->incomplete = 1;
      break;
    }
    l->trie_count = e->data.trie.count;
    memcpy(l->trie, e->data.trie.nodes, l->trie_count * sizeof l->trie[0]);
    break;
  case CLAB_EVENT_READ:
    if (l->read_count >= 64) {
      l->incomplete = 1;
      break;
    }
    l->reads[l->read_count].begin = e->data.read.begin;
    l->reads[l->read_count++].end = e->data.read.end;
    break;
  case CLAB_EVENT_CRC:
  case CLAB_EVENT_PACKED:
    break;
  }
}
static void symbol(FILE *out, uint8_t c) {
  if (c >= 33 && c <= 126 && c != '\\')
    fputc((int)c, out);
  else
    fprintf(out, "\\x%02X", (unsigned)c);
}
static void bytes(FILE *out, const uint8_t *p, size_t n) {
  for (size_t i = 0; i < n; i++)
    symbol(out, p[i]);
}
static void bits(FILE *out, const uint8_t *p, size_t begin, size_t end) {
  for (size_t i = begin; i < end; i++) {
    if (i > begin && (i - begin) % 32 == 0)
      fprintf(out, "\n  ");
    fputc((((unsigned)p[i / 8] >> (7u - (unsigned)(i % 8))) & 1u) ? '1' : '0',
          out);
  }
}
static int pause_step(int step, FILE *out, FILE *in) {
  if (!step)
    return 0;
  for (;;) {
    if (fprintf(out, "[Enter continua, q cancela] ") < 0 || fflush(out) == EOF)
      return 5;
    if (!isatty(fileno(in))) {
      struct pollfd fd = {fileno(in), POLLIN, 0};
      int ready = poll(&fd, 1, 100);
      if (ready < 0)
        return 5;
      if (!ready) {
        fprintf(out, "\nApresentação incompleta: entrada indisponível.\n");
        return 1;
      }
    }
    int c = fgetc(in);
    if (c == EOF) {
      if (ferror(in))
        return 5;
      fprintf(out, "\nApresentação interrompida por EOF.\n");
      return 1;
    }
    int first = c, extra = 0, last = c;
    while (c != '\n' && c != EOF) {
      if (!isatty(fileno(in))) {
        struct pollfd fd = {fileno(in), POLLIN, 0};
        int ready = poll(&fd, 1, 100);
        if (ready < 0)
          return 5;
        if (!ready) {
          fprintf(out, "\nApresentação incompleta: entrada indisponível.\n");
          return 1;
        }
      }
      c = fgetc(in);
      if (c != '\n' && c != EOF) {
        if (extra < 2) ++extra;
        last = c;
      }
    }
    if (c == EOF && ferror(in))
      return 5;
    if (first == '\r' && c == '\n' && !extra) return 0;
    if (first == 'q' && extra == 1 && last == '\r') extra = 0;
    if (first == 'q' && !extra) {
      fprintf(out, "Apresentação cancelada.\n");
      return 1;
    }
    if (first == '\n')
      return 0;
    fprintf(out, "Use Enter ou q.\n");
  }
}

int clab_demo(const uint8_t *input, size_t n, int step, int mode, FILE *out,
              FILE *in) {
  if (n > 64)
    return 4;
  uint8_t payload[64], container[220], work[64], restored[64];
  size_t size = 0, got = 0;
  lesson_t lesson = {0};
  clab_trace_t trace = {collect, &lesson, 200, 0, false};
  clab_status_t st = clab_huffman_encode_traced(
      input, n, 64, sizeof container, payload, sizeof payload, container,
      sizeof container, &size, &trace);
  if (st != CLAB_STATUS_OK)
    return 5;
  st = clab_huffman_decode_traced(container, size, sizeof container, 64, work,
                                  sizeof work, restored, sizeof restored, &got,
                                  &trace);
  if (st != CLAB_STATUS_OK || got != n || (n && memcmp(input, restored, n)))
    return 5;
  clab_huf1_view_t view;
  if (clab_huf1_parse(container, size, 64, &view) != CLAB_STATUS_OK)
    return 5;
  fprintf(out,
          "\n=== Laboratório Huffman ===\nEntrada (%zu bytes, UTF-8 é "
          "processado em bytes): ",
          n);
  bytes(out, input, n);
  fprintf(out, "\nBytes: ");
  for (size_t i = 0; i < n; i++) {
    if (i && i % 8 == 0)
      fprintf(out, "\n       ");
    fprintf(out, "%02X%s", input[i], i + 1 < n ? " " : "");
  }
  fputc('\n', out);
  if (trace.truncated || lesson.incomplete) {
    fprintf(out, "Rastro parcial (%zu eventos); detalhes omitidos.\n",
            trace.delivered);
    goto summary;
  }
  if (mode != 2) {
    fprintf(out, "\n--- Frequências ---\n");
    size_t page = 0;
    uint64_t max_frequency = 0;
    for (size_t i = 0; i < 256; i++)
      if (lesson.histogram.frequencies[i] > max_frequency)
        max_frequency = lesson.histogram.frequencies[i];
    for (size_t i = 0; i < 256; i++)
      if (lesson.histogram.frequencies[i]) {
        symbol(out, (uint8_t)i);
        fprintf(out, " 0x%02X %3" PRIu64 " ", (unsigned)i,
                lesson.histogram.frequencies[i]);
        for (uint64_t j = 0;
             j < (lesson.histogram.frequencies[i] * 20 + max_frequency - 1) /
                     max_frequency;
             j++)
          fputc('#', out);
        fputc('\n', out);
        if (++page % 12 == 0) {
          int rc = pause_step(step, out, in);
          if (rc)
            return rc == 1 ? 0 : rc;
        }
      }
    fprintf(out, "Heap inicial (vetor interno): ");
    for (size_t i = 0; i < lesson.heap_count; i++) {
      if (i && i % 4 == 0)
        fprintf(out, "\n  ");
      fprintf(out, "#%u:%" PRIu64 " ", lesson.heap[i].node_id,
              lesson.heap[i].weight);
    }
    fputc('\n', out);
    fprintf(out, "Escolha gulosa: unir os dois menores pesos; empates usam "
                 "menor símbolo e ID de criação.\n");
    uint64_t cost = 0;
    clab_heap_entry_t members[64];
    size_t member_count = lesson.heap_count;
    memcpy(members, lesson.heap, member_count * sizeof members[0]);
    for (size_t i = 0; i < lesson.merge_count; i++) {
      cost += lesson.merges[i].parent.weight;
      fprintf(out,
              "> Mínimos #%u (%" PRIu64 ") + #%u (%" PRIu64 ") -> #%u (%" PRIu64
              "); custo acumulado: %" PRIu64 " bits\n",
              lesson.merges[i].left.node_id, lesson.merges[i].left.weight,
              lesson.merges[i].right.node_id, lesson.merges[i].right.weight,
              lesson.merges[i].parent.node_id, lesson.merges[i].parent.weight,
              cost);
      uint16_t remove[2] = {lesson.merges[i].left.node_id,
                            lesson.merges[i].right.node_id};
      for (size_t j = 0; j < 2; j++) {
        size_t k = 0;
        while (k < member_count && members[k].node_id != remove[j])
          k++;
        if (k == member_count)
          return 5;
        members[k] = members[--member_count];
      }
      members[member_count++] = lesson.merges[i].parent;
      fprintf(out, "  Membros restantes (sem ordem): ");
      for (size_t j = 0; j < member_count; j++) {
        if (j && j % 8 == 0)
          fprintf(out, "\n  ");
        fprintf(out, "#%u ", members[j].node_id);
      }
      fputc('\n', out);
      int rc = pause_step(step, out, in);
      if (rc)
        return rc == 1 ? 0 : rc;
    }
    fprintf(out, "\n--- Árvore de construção (arestas 0/1) ---\n");
    if (!lesson.tree.node_count)
      fprintf(out, "Árvore vazia.\n");
    for (size_t i = 0; i < lesson.tree.node_count; i++) {
      clab_huffman_node_t *node = &lesson.tree.nodes[i];
      fprintf(out, "#%zu peso=%" PRIu64, i, node->weight);
      if (node->left == CLAB_HUFFMAN_INVALID_NODE) {
        fprintf(out, " símbolo=");
        symbol(out, node->min_symbol);
      } else
        fprintf(out, " -> 0:#%u 1:#%u", node->left, node->right);
      fputc('\n', out);
      if ((i + 1) % 12 == 0) {
        int rc = pause_step(step, out, in);
        if (rc)
          return rc == 1 ? 0 : rc;
      }
    }
  }
  if (view.layout.symbol_count == 1)
    fprintf(out,
            "Um símbolo: profundidade estrutural zero, código de um bit 0.\n");
  fprintf(out, "\n--- Comprimentos e códigos canônicos ---\n");
  size_t code_rows = 0;
  for (size_t i = 0; i < 256; i++)
    if (lesson.lengths[i]) {
      symbol(out, (uint8_t)i);
      fprintf(out, " 0x%02X %u bits: ", (unsigned)i, lesson.lengths[i]);
      bits(out, lesson.codes[i].bytes, 0, lesson.lengths[i]);
      fprintf(out, " (peso: %" PRIu64 " bits)",
              lesson.histogram.frequencies[i] * (uint64_t)lesson.lengths[i]);
      fputc('\n', out);
      if (++code_rows % 12 == 0) {
        int rc = pause_step(step, out, in);
        if (rc)
          return rc == 1 ? 0 : rc;
      }
    }
  fprintf(out, "\n--- Árvore de decodificação canônica (arestas 0/1) ---\n");
  for (size_t i = 0; i < lesson.trie_count; i++) {
    fprintf(out, "#%zu", i);
    if (lesson.trie[i].symbol >= 0) {
      fprintf(out, " símbolo=");
      symbol(out, (uint8_t)lesson.trie[i].symbol);
    } else
      for (unsigned j = 0; j < 2; j++)
        if (lesson.trie[i].child[j] >= 0)
          fprintf(out, " -> %u:#%d", j, lesson.trie[i].child[j]);
    fputc('\n', out);
    if ((i + 1) % 12 == 0) {
      int rc = pause_step(step, out, in);
      if (rc)
        return rc == 1 ? 0 : rc;
    }
  }
  if (mode != 1) {
    fprintf(out, "\n--- Codificação ---\n");
    for (size_t i = 0; i < lesson.write_count; i++) {
      fprintf(out, "[%zu,%zu) ", lesson.writes[i].begin, lesson.writes[i].end);
      symbol(out, lesson.writes[i].symbol);
      fprintf(out, " -> ");
      bits(out, view.payload, lesson.writes[i].begin, lesson.writes[i].end);
      fputc('\n', out);
      int rc = pause_step(step, out, in);
      if (rc)
        return rc == 1 ? 0 : rc;
    }
  }
  fprintf(out, "Bits úteis: ");
  for (size_t i = 0; i < (size_t)view.metadata.payload_bits; i++) {
    if (i && i % 24 == 0)
      fprintf(out, "\n             ");
    bits(out, view.payload, i, i + 1);
  }
  fprintf(out, "\nPayload hexadecimal: ");
  for (size_t i = 0; i < view.layout.payload_bytes; i++)
    fprintf(out, "%02X%s", view.payload[i],
            i + 1 < view.layout.payload_bytes ? " " : "");
  fprintf(out, "\nPadding: %u bits zero [",
          (unsigned)((8u - view.metadata.payload_bits % 8u) % 8u));
  for (size_t i = (size_t)view.metadata.payload_bits;
       i < view.layout.payload_bytes * 8; i++)
    fputc('0', out);
  fprintf(out, "]\n");
  if (mode != 1) {
    fprintf(out, "\n--- Decodificação ---\n");
    for (size_t i = 0; i < lesson.read_count; i++) {
      fprintf(out, "[%zu,%zu) ", lesson.reads[i].begin, lesson.reads[i].end);
      bits(out, view.payload, lesson.reads[i].begin, lesson.reads[i].end);
      fprintf(out, " -> ");
      symbol(out, restored[i]);
      fputc('\n', out);
      int rc = pause_step(step, out, in);
      if (rc)
        return rc == 1 ? 0 : rc;
    }
  }
summary:
  fprintf(out, "\nCRC32 verificado: %08" PRIX32 "\nRestaurado: ",
          view.metadata.crc32);
  bytes(out, restored, got);
  fprintf(out,
          "\nOriginal: %zu bytes\nPayload: %" PRIu64
          " bits úteis, %zu bytes\nCabeçalho fixo: 28 bytes\nTabela de "
          "símbolos: %u bytes\nMetadados: %zu bytes\nContainer: %zu bytes\n",
          n, view.metadata.payload_bits, view.layout.payload_bytes,
          (unsigned)view.layout.symbol_count * 2u, view.layout.header_bytes,
          size);
  if (n)
    fprintf(
        out, "Redução de bits úteis: %.2f%%\nVariação do container: %+.2f%%\n",
        100.0 * (1.0 - (double)view.metadata.payload_bits / (8.0 * (double)n)),
        100.0 * ((double)size / (double)n - 1.0));
  else
    fprintf(out, "Taxas: N/A para entrada vazia.\n");
  fprintf(out, "Metadados podem superar a economia para entradas pequenas. "
               "CRC32 detecta corrupção, não autentica.\n");
  return ferror(out) ? 5 : 0;
}
