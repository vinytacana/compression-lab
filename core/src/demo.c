#define _GNU_SOURCE
#include "demo.h"
#include "compression_lab/huf1.h"
#include "trace.h"
#include <errno.h>
#include <inttypes.h>
#include <poll.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

/* A per-invocation stream keeps presentation output bounded.  The final
 * twelve lines are reserved for an interruption notice and verified totals. */
typedef struct {
  FILE *target;
  size_t lines, column, width;
  int stopped, summary;
} output_limit_t;
static ssize_t limited_write(void *context, const char *buffer, size_t length) {
  output_limit_t *o = context;
  for (size_t i = 0; i < length; ++i) {
    unsigned char c = (unsigned char)buffer[i];
    if (o->stopped && !o->summary)
      continue;
    int continuation = (c & 0xc0u) == 0x80u;
    if (c != '\n' && !continuation && o->column >= o->width) {
      if (!o->summary && o->lines >= 950) {
        o->stopped = 1;
        continue;
      }
      if (fputc('\n', o->target) == EOF)
        return -1;
      o->lines++;
      o->column = 0;
    }
    if (c == '\n' && !o->summary && o->lines >= 950) {
      o->stopped = 1;
      continue;
    }
    if (fputc(c, o->target) == EOF)
      return -1;
    if (c == '\n') {
      o->lines++;
      o->column = 0;
    } else if (!continuation)
      o->column++;
  }
  return (ssize_t)length;
}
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
static int pause_step(int step, FILE *out, FILE *in, output_limit_t *limit) {
  if (fflush(out) == EOF)
    return 5;
  if (limit->stopped)
    return 2;
  if (!step)
    return 0;
  for (;;) {
    if (fprintf(out, "[Enter continua, q cancela] ") < 0 ||
        fflush(out) == EOF || fflush(limit->target) == EOF)
      return 5;
    if (limit->stopped)
      return 2;
    if (!isatty(fileno(in))) {
      struct pollfd fd = {fileno(in), POLLIN, 0};
      int ready = poll(&fd, 1, 100);
      if (ready < 0)
        return 5;
      if (!ready) {
        fprintf(out, "\nApresentação incompleta: entrada indisponível.\n");
        return 3;
      }
    }
    int c = fgetc(in);
    if (c == EOF) {
      if (ferror(in))
        return 5;
      fprintf(out, "\nApresentação interrompida por EOF.\n");
      return 3;
    }
    int first = c, extra = 0, last = c;
    size_t input_bytes = 1;
    while (c != '\n' && c != EOF) {
      if (!isatty(fileno(in))) {
        struct pollfd fd = {fileno(in), POLLIN, 0};
        int ready = poll(&fd, 1, 100);
        if (ready < 0)
          return 5;
        if (!ready) {
          fprintf(out, "\nApresentação incompleta: entrada indisponível.\n");
          return 3;
        }
      }
      if (++input_bytes > 4096) {
        fprintf(out, "\nApresentação incompleta: entrada longa demais.\n");
        return 3;
      }
      c = fgetc(in);
      if (c != '\n' && c != EOF) {
        if (extra < 2)
          ++extra;
        last = c;
      }
    }
    if (c == EOF) {
      if (ferror(in))
        return 5;
      fprintf(out, "\nApresentação interrompida por EOF.\n");
      return 3;
    }
    if (first == '\r' && c == '\n' && !extra)
      return 0;
    if (first == 'q' && extra == 1 && last == '\r')
      extra = 0;
    if (first == 'q' && !extra) {
      fprintf(out, "Apresentação cancelada.\n");
      return 1;
    }
    if (first == '\n')
      return 0;
    fprintf(out, "Use Enter ou q.\n");
  }
}

/* Both displays traverse the captured snapshots, without constructing codes. */
static void tree_diagram(FILE *out, const lesson_t *l, int canonical) {
  struct item {
    int node;
    unsigned depth, edge;
    uint16_t mask;
  } stack[127];
  size_t used = 0;
  int root = canonical ? (l->trie_count && l->histogram.distinct ? 0 : -1)
                       : (l->tree.node_count ? (int)l->tree.root : -1);
  if (root < 0)
    return;
  stack[used++] = (struct item){root, 0, 0, 0};
  while (used) {
    struct item cur = stack[--used];
    for (unsigned j = 0; j < cur.depth; j++)
      fprintf(out, (cur.mask & (uint16_t)(1u << j)) ? "|   " : "    ");
    if (cur.depth)
      fprintf(out, "%s-- %u: ",
              (cur.mask & (uint16_t)(1u << (cur.depth - 1))) ? "|" : "`",
              cur.edge);
    int left, right, sym = -1;
    if (canonical) {
      left = l->trie[cur.node].child[0];
      right = l->trie[cur.node].child[1];
      sym = l->trie[cur.node].symbol;
    } else {
      clab_huffman_node_t node = l->tree.nodes[cur.node];
      left = node.left == CLAB_HUFFMAN_INVALID_NODE ? -1 : (int)node.left;
      right = node.right == CLAB_HUFFMAN_INVALID_NODE ? -1 : (int)node.right;
      if (left < 0)
        sym = node.min_symbol;
    }
    if (sym >= 0)
      symbol(out, (uint8_t)sym);
    else
      fprintf(out, "#%d", cur.node);
    if (!canonical)
      fprintf(out, " (%" PRIu64 ")", l->tree.nodes[cur.node].weight);
    fputc('\n', out);
    if (cur.depth >= 11)
      continue;
    if (right >= 0)
      stack[used++] = (struct item){right, cur.depth + 1, 1, cur.mask};
    if (left >= 0)
      stack[used++] =
          (struct item){left, cur.depth + 1, 0,
                        (uint16_t)(cur.mask | (uint16_t)(1u << cur.depth))};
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
  FILE *destination = out;
  struct winsize ws = {0};
  size_t width = 80;
  if (isatty(fileno(destination)) &&
      ioctl(fileno(destination), TIOCGWINSZ, &ws) == 0 && ws.ws_col >= 20)
    width = ws.ws_col;
  output_limit_t limit = {destination, 0, 0, width, 0, 0};
  cookie_io_functions_t io = {.write = limited_write};
  out = fopencookie(&limit, "w", io);
  if (!out)
    return 5;
  setvbuf(out, NULL, _IONBF, 0);
  int playback = 0;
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
          int rc = pause_step(step, out, in, &limit);
          if (rc) {
            playback = rc;
            goto summary;
          }
        }
      }
    if (page % 12 != 0 || page == 0) {
      int rc = pause_step(step, out, in, &limit);
      if (rc) {
        playback = rc;
        goto summary;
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
      fprintf(out, "  Seleções: ");
      for (size_t k = 0; k < 2; k++) {
        clab_heap_entry_t e =
            k ? lesson.merges[i].right : lesson.merges[i].left;
        const clab_huffman_node_t *node = &lesson.tree.nodes[e.node_id];
        if (k)
          fprintf(out, " + ");
        if (node->left == CLAB_HUFFMAN_INVALID_NODE)
          symbol(out, node->min_symbol);
        else
          fprintf(out, "#%u", e.node_id);
        fprintf(out, " (%" PRIu64 ")", e.weight);
      }
      fputc('\n', out);
      uint16_t remove[2] = {lesson.merges[i].left.node_id,
                            lesson.merges[i].right.node_id};
      for (size_t j = 0; j < 2; j++) {
        size_t k = 0;
        while (k < member_count && members[k].node_id != remove[j])
          k++;
        if (k == member_count) {
          playback = 5;
          goto summary;
        }
        members[k] = members[--member_count];
      }
      members[member_count++] = lesson.merges[i].parent;
      fprintf(out, "  Membros restantes (sem ordem): ");
      for (size_t j = 0; j < member_count && j < 8; j++) {
        if (j && j % 8 == 0)
          fprintf(out, "\n  ");
        fprintf(out, "#%u:%" PRIu64 " ", members[j].node_id, members[j].weight);
      }
      if (member_count > 8)
        fprintf(out, "... (+%zu)", member_count - 8);
      fputc('\n', out);
      int rc = pause_step(step, out, in, &limit);
      if (rc) {
        playback = rc;
        goto summary;
      }
    }
    fprintf(out, "\n--- Árvore de construção (arestas 0/1) ---\n");
    if (limit.width >= 72 && lesson.histogram.distinct <= 12)
      tree_diagram(out, &lesson, 0);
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
        int rc = pause_step(step, out, in, &limit);
        if (rc) {
          playback = rc;
          goto summary;
        }
      }
    }
  }
  if (mode != 2 && lesson.tree.node_count % 12 != 0) {
    int rc = pause_step(step, out, in, &limit);
    if (rc) {
      playback = rc;
      goto summary;
    }
  }
  if (view.layout.symbol_count == 1)
    fprintf(out, "Um símbolo: profundidade estrutural zero e custo de fusão "
                 "zero; cada byte usa um bit 0.\n");
  fprintf(out, "\n--- Comprimentos e códigos canônicos ---\n");
  size_t code_rows = 0;
  for (size_t i = 0; i < 256; i++)
    if (lesson.lengths[i]) {
      symbol(out, (uint8_t)i);
      fprintf(out, " 0x%02X %u %s: ", (unsigned)i, lesson.lengths[i],
              lesson.lengths[i] == 1 ? "bit" : "bits");
      bits(out, lesson.codes[i].bytes, 0, lesson.lengths[i]);
      uint64_t contribution =
          lesson.histogram.frequencies[i] * (uint64_t)lesson.lengths[i];
      fprintf(out, " (peso: %" PRIu64 " %s)", contribution,
              contribution == 1 ? "bit" : "bits");
      fputc('\n', out);
      if (++code_rows % 12 == 0) {
        int rc = pause_step(step, out, in, &limit);
        if (rc) {
          playback = rc;
          goto summary;
        }
      }
    }
  if (code_rows % 12 != 0 || code_rows == 0) {
    int rc = pause_step(step, out, in, &limit);
    if (rc) {
      playback = rc;
      goto summary;
    }
  }
  fprintf(out, "\n--- Árvore de decodificação canônica (arestas 0/1) ---\n");
  if (limit.width >= 72 && lesson.histogram.distinct <= 12)
    tree_diagram(out, &lesson, 1);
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
      int rc = pause_step(step, out, in, &limit);
      if (rc) {
        playback = rc;
        goto summary;
      }
    }
  }
  if (lesson.trie_count % 12 != 0) {
    int rc = pause_step(step, out, in, &limit);
    if (rc) {
      playback = rc;
      goto summary;
    }
  }
  if (mode != 1 && mode != 2) {
    fprintf(out, "\n--- Codificação ---\n");
    for (size_t i = 0; i < lesson.write_count; i++) {
      fprintf(out, "[%zu,%zu) ", lesson.writes[i].begin, lesson.writes[i].end);
      symbol(out, lesson.writes[i].symbol);
      fprintf(out, " -> ");
      bits(out, view.payload, lesson.writes[i].begin, lesson.writes[i].end);
      fputc('\n', out);
      int rc = pause_step(step, out, in, &limit);
      if (rc) {
        playback = rc;
        goto summary;
      }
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
  unsigned padding = (unsigned)((8u - view.metadata.payload_bits % 8u) % 8u);
  fprintf(out, "\nPadding: %u %s zero [", padding,
          padding == 1 ? "bit" : "bits");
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
      int rc = pause_step(step, out, in, &limit);
      if (rc) {
        playback = rc;
        goto summary;
      }
    }
  }
summary:
  if (fflush(out) == EOF)
    playback = 5;
  limit.summary = 1;
  if (limit.stopped)
    fprintf(out, "\nApresentação incompleta: limite de saída atingido.\n");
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
  int failed = ferror(out) || fflush(out) == EOF;
  if (fclose(out) == EOF)
    failed = 1;
  if (failed || ferror(destination) || playback == 5)
    return 5;
  if (playback == 3)
    return 6;
  if (playback == 1 || playback == 2)
    return 7;
  return 0;
}
