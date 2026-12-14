#include "compression_lab/huffman_encoder.h"
#include "compression_lab/bitstream.h"
#include "compression_lab/canonical_codes.h"
#include "compression_lab/crc32.h"
#include "compression_lab/histogram.h"
#include "compression_lab/huf1.h"
#include "compression_lab/huffman_lengths.h"
#include "compression_lab/huffman_tree.h"
#include "huffman_encoder_internal.h"
#include "trace.h"

typedef struct encoder_plan {
    clab_huf1_metadata_t metadata;
    clab_huf1_layout_t layout;
    clab_canonical_code_t codes[256];
} encoder_plan_t;
static clab_status_t plan(const uint8_t *input, size_t length, uint64_t max_input,
                          size_t max_container, encoder_plan_t *p, clab_trace_t *trace) {
    if ((uintmax_t)length > UINT64_MAX || (uintmax_t)length > max_input)
        return CLAB_STATUS_RESOURCE_LIMIT;
    clab_histogram_t hist;
    clab_huffman_tree_t tree;
    clab_crc32_t crc;
    if (clab_histogram_init(&hist) != CLAB_STATUS_OK ||
        clab_histogram_update(&hist, input, length) != CLAB_STATUS_OK)
        return CLAB_STATUS_RESOURCE_LIMIT;
    if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_HISTOGRAM}; e.data.histogram = &hist; clab_trace_emit(trace, &e); }
    if (clab_huffman_tree_build_traced(&hist, &tree, trace) != CLAB_STATUS_OK) return CLAB_STATUS_INTERNAL_ERROR;
    if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_TREE}; e.data.tree = &tree; clab_trace_emit(trace, &e); }
    if (clab_huffman_lengths(&tree, p->metadata.lengths) != CLAB_STATUS_OK) return CLAB_STATUS_INTERNAL_ERROR;
    if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_LENGTHS}; e.data.lengths = p->metadata.lengths; clab_trace_emit(trace, &e); }
    if (clab_canonical_codes(p->metadata.lengths, p->codes) != CLAB_STATUS_OK) return CLAB_STATUS_INTERNAL_ERROR;
    if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_CODES}; e.data.codes = p->codes; clab_trace_emit(trace, &e); }
    uint64_t bits;
    if (clab_encoder_payload_bits(hist.frequencies, p->metadata.lengths, &bits) != CLAB_STATUS_OK)
        return CLAB_STATUS_RESOURCE_LIMIT;
    p->metadata.original_size = (uint64_t)length;
    p->metadata.payload_bits = bits;
    if (clab_crc32_init(&crc) != CLAB_STATUS_OK ||
        clab_crc32_update(&crc, input, length) != CLAB_STATUS_OK ||
        clab_crc32_final(&crc, &p->metadata.crc32) != CLAB_STATUS_OK)
        return CLAB_STATUS_INTERNAL_ERROR;
    clab_status_t st = clab_huf1_measure(&p->metadata, max_input, &p->layout);
    if (st != CLAB_STATUS_OK)
        return st == CLAB_STATUS_RESOURCE_LIMIT ? st : CLAB_STATUS_INTERNAL_ERROR;
    if (p->layout.total_bytes > max_container)
        return CLAB_STATUS_RESOURCE_LIMIT;
    return CLAB_STATUS_OK;
}
clab_status_t clab_huffman_encode_measure(const uint8_t *input, size_t length, uint64_t max_input,
                                          size_t max_container, size_t *container_bytes,
                                          size_t *workspace_bytes) {
    if ((!input && length) || !container_bytes || !workspace_bytes ||
        container_bytes == workspace_bytes)
        return CLAB_STATUS_INVALID_ARGUMENT;
    encoder_plan_t p;
    clab_status_t st = plan(input, length, max_input, max_container, &p, NULL);
    if (st)
        return st;
    *container_bytes = p.layout.total_bytes;
    *workspace_bytes = p.layout.payload_bytes;
    return CLAB_STATUS_OK;
}
clab_status_t clab_huffman_encode_traced(const uint8_t *input, size_t length, uint64_t max_input,
                                  size_t max_container, uint8_t *workspace,
                                  size_t workspace_capacity, uint8_t *output,
                                  size_t output_capacity, size_t *written, clab_trace_t *trace) {
    if ((!input && length) || (!workspace && workspace_capacity) || !output || !written)
        return CLAB_STATUS_INVALID_ARGUMENT;
    encoder_plan_t p;
    clab_status_t st = plan(input, length, max_input, max_container, &p, trace);
    if (st)
        return st;
    if (workspace_capacity < p.layout.payload_bytes || output_capacity < p.layout.total_bytes)
        return CLAB_STATUS_RESOURCE_LIMIT;
    clab_bit_writer_t writer;
    if (clab_bit_writer_init(&writer, workspace, p.layout.payload_bytes) != CLAB_STATUS_OK)
        return CLAB_STATUS_INTERNAL_ERROR;
    for (size_t i = 0; i < length; ++i) {
        size_t begin = writer.bits;
        if (clab_bit_writer_sequence(&writer, p.codes[input[i]].bytes, p.codes[input[i]].length) != CLAB_STATUS_OK) return CLAB_STATUS_INTERNAL_ERROR;
        if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_WRITE}; e.data.write.index = i; e.data.write.symbol = input[i]; e.data.write.begin = begin; e.data.write.end = writer.bits; clab_trace_emit(trace, &e); }
    }
    size_t bits, bytes;
    if (clab_bit_writer_finish(&writer, &bits, &bytes) != CLAB_STATUS_OK ||
        (uint64_t)bits != p.metadata.payload_bits || bytes != p.layout.payload_bytes)
        return CLAB_STATUS_INTERNAL_ERROR;
    size_t result;
    st = clab_huf1_serialize(&p.metadata, workspace, bytes, max_input, output, output_capacity,
                             &result);
    if (st != CLAB_STATUS_OK)
        return st == CLAB_STATUS_RESOURCE_LIMIT ? st : CLAB_STATUS_INTERNAL_ERROR;
    if (clab_trace_ready(trace)) { clab_event_t e = {.kind = CLAB_EVENT_PACKED}; e.data.packed.payload = workspace; e.data.packed.bytes = bytes; e.data.packed.bits = p.metadata.payload_bits; e.data.packed.container_bytes = result; e.data.packed.crc = p.metadata.crc32; clab_trace_emit(trace, &e); }
    *written = result;
    return CLAB_STATUS_OK;
}

clab_status_t clab_huffman_encode(const uint8_t *i, size_t n, uint64_t m, size_t c, uint8_t *w, size_t wc, uint8_t *o, size_t oc, size_t *z) { return clab_huffman_encode_traced(i,n,m,c,w,wc,o,oc,z,NULL); }
