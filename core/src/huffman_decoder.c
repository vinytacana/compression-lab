#include "compression_lab/huffman_decoder.h"
#include "compression_lab/bitstream.h"
#include "compression_lab/canonical_codes.h"
#include "compression_lab/crc32.h"
#include "compression_lab/huf1.h"
#include <string.h>
#include "trace.h"

typedef clab_decode_node_t decode_node_t;
static void node_init(decode_node_t *node) {
    node->child[0] = -1;
    node->child[1] = -1;
    node->symbol = -1;
}
static clab_status_t parse(const uint8_t *input, size_t input_size, size_t max_input,
                           uint64_t max_output, clab_huf1_view_t *view) {
    if (input_size > max_input)
        return CLAB_STATUS_RESOURCE_LIMIT;
    return clab_huf1_parse(input, input_size, max_output, view);
}
clab_status_t clab_huffman_decode_measure(const uint8_t *input, size_t input_size, size_t max_input,
                                          uint64_t max_output, size_t *output_bytes,
                                          size_t *workspace_bytes) {
    if (!input || !output_bytes || !workspace_bytes || output_bytes == workspace_bytes)
        return CLAB_STATUS_INVALID_ARGUMENT;
    clab_huf1_view_t view;
    clab_status_t st = parse(input, input_size, max_input, max_output, &view);
    if (st)
        return st;
    size_t n = (size_t)view.metadata.original_size;
    *output_bytes = n;
    *workspace_bytes = n;
    return CLAB_STATUS_OK;
}
clab_status_t clab_huffman_decode_traced(const uint8_t *input, size_t input_size, size_t max_input,
                                  uint64_t max_output, uint8_t *workspace,
                                  size_t workspace_capacity, uint8_t *output,
                                  size_t output_capacity, size_t *written, clab_trace_t *trace) {
    if (!input || (!workspace && workspace_capacity) || (!output && output_capacity) || !written)
        return CLAB_STATUS_INVALID_ARGUMENT;
    clab_huf1_view_t view;
    clab_status_t st = parse(input, input_size, max_input, max_output, &view);
    if (st)
        return st;
    size_t n = (size_t)view.metadata.original_size;
    if (n > workspace_capacity || n > output_capacity)
        return CLAB_STATUS_RESOURCE_LIMIT;
    clab_canonical_code_t codes[256];
    if (clab_canonical_codes(view.metadata.lengths, codes) != CLAB_STATUS_OK)
        return CLAB_STATUS_INTERNAL_ERROR;
    decode_node_t nodes[511];
    size_t count = 1;
    node_init(&nodes[0]);
    for (unsigned symbol = 0; symbol < 256; ++symbol) {
        size_t at = 0;
        unsigned length = codes[symbol].length;
        for (unsigned j = 0; j < length; ++j) {
            unsigned bit = ((unsigned)codes[symbol].bytes[j / 8u] >> (7u - j % 8u)) & 1u;
            if (nodes[at].symbol >= 0)
                return CLAB_STATUS_INTERNAL_ERROR;
            if (nodes[at].child[bit] < 0) {
                if (count >= 511)
                    return CLAB_STATUS_INTERNAL_ERROR;
                node_init(&nodes[count]);
                nodes[at].child[bit] = (int16_t)count;
                ++count;
            }
            at = (size_t)nodes[at].child[bit];
        }
        if (length) {
            if (nodes[at].symbol >= 0 || nodes[at].child[0] >= 0 || nodes[at].child[1] >= 0)
                return CLAB_STATUS_INTERNAL_ERROR;
            nodes[at].symbol = (int16_t)symbol;
        }
    }
    if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_TRIE}; e.data.trie.nodes = nodes; e.data.trie.count = count; clab_trace_emit(trace, &e); }
    clab_bit_reader_t reader;
    if (clab_bit_reader_init(&reader, view.payload, view.layout.payload_bytes,
                             (size_t)view.metadata.payload_bits) != CLAB_STATUS_OK)
        return CLAB_STATUS_INTERNAL_ERROR;
    uint8_t seen[256] = {0};
    size_t produced = 0, at = 0, begin = 0;
    for (size_t i = 0; i < (size_t)view.metadata.payload_bits; ++i) {
        unsigned bit;
        if (clab_bit_reader_bit(&reader, &bit) != CLAB_STATUS_OK)
            return CLAB_STATUS_INTERNAL_ERROR;
        if (nodes[at].child[bit] < 0)
            return CLAB_STATUS_MALFORMED_INPUT;
        at = (size_t)nodes[at].child[bit];
        if (nodes[at].symbol >= 0) {
            if (produced >= n)
                return CLAB_STATUS_MALFORMED_INPUT;
            uint8_t symbol = (uint8_t)nodes[at].symbol;
            workspace[produced++] = symbol;
            seen[symbol] = 1;
            if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_READ}; e.data.read.index = produced - 1; e.data.read.leaf = at; e.data.read.begin = begin; e.data.read.end = reader.position; clab_trace_emit(trace, &e); }
            begin = reader.position;
            at = 0;
        }
    }
    if (at != 0 || produced != n || reader.position != reader.bits)
        return CLAB_STATUS_MALFORMED_INPUT;
    for (unsigned i = 0; i < 256; ++i)
        if (view.metadata.lengths[i] && !seen[i])
            return CLAB_STATUS_MALFORMED_INPUT;
    clab_crc32_t crc;
    uint32_t checksum;
    if (clab_crc32_init(&crc) != CLAB_STATUS_OK ||
        clab_crc32_update(&crc, workspace, n) != CLAB_STATUS_OK ||
        clab_crc32_final(&crc, &checksum) != CLAB_STATUS_OK)
        return CLAB_STATUS_INTERNAL_ERROR;
    if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_CRC}; e.data.crc.declared = view.metadata.crc32; e.data.crc.computed = checksum; clab_trace_emit(trace, &e); }
    if (checksum != view.metadata.crc32)
        return CLAB_STATUS_MALFORMED_INPUT;
    if (n)
        memcpy(output, workspace, n);
    *written = n;
    return CLAB_STATUS_OK;
}

clab_status_t clab_huffman_decode(const uint8_t *i, size_t n, size_t m, uint64_t l, uint8_t *w, size_t wc, uint8_t *o, size_t oc, size_t *z) { return clab_huffman_decode_traced(i,n,m,l,w,wc,o,oc,z,NULL); }
