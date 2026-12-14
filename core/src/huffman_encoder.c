#include "compression_lab/huffman_encoder.h"
#include "compression_lab/bitstream.h"
#include "compression_lab/canonical_codes.h"
#include "compression_lab/crc32.h"
#include "compression_lab/histogram.h"
#include "compression_lab/huf1.h"
#include "compression_lab/huffman_lengths.h"
#include "compression_lab/huffman_tree.h"

typedef struct encoder_plan {
    clab_huf1_metadata_t metadata;
    clab_huf1_layout_t layout;
    clab_canonical_code_t codes[256];
} encoder_plan_t;
static clab_status_t plan(const uint8_t *input, size_t length, uint64_t max_input,
                          size_t max_container, encoder_plan_t *p) {
    if ((uintmax_t)length > UINT64_MAX || (uintmax_t)length > max_input)
        return CLAB_STATUS_RESOURCE_LIMIT;
    clab_histogram_t hist;
    clab_huffman_tree_t tree;
    clab_crc32_t crc;
    if (clab_histogram_init(&hist) != CLAB_STATUS_OK ||
        clab_histogram_update(&hist, input, length) != CLAB_STATUS_OK)
        return CLAB_STATUS_RESOURCE_LIMIT;
    if (clab_huffman_tree_build(&hist, &tree) != CLAB_STATUS_OK ||
        clab_huffman_lengths(&tree, p->metadata.lengths) != CLAB_STATUS_OK ||
        clab_canonical_codes(p->metadata.lengths, p->codes) != CLAB_STATUS_OK)
        return CLAB_STATUS_INTERNAL_ERROR;
    uint64_t bits = 0;
    for (size_t i = 0; i < 256; ++i) {
        uint64_t f = hist.frequencies[i], l = p->metadata.lengths[i];
        if (l && f > UINT64_MAX / l)
            return CLAB_STATUS_RESOURCE_LIMIT;
        uint64_t add = f * l;
        if (bits > UINT64_MAX - add)
            return CLAB_STATUS_RESOURCE_LIMIT;
        bits += add;
    }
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
    clab_status_t st = plan(input, length, max_input, max_container, &p);
    if (st)
        return st;
    *container_bytes = p.layout.total_bytes;
    *workspace_bytes = p.layout.payload_bytes;
    return CLAB_STATUS_OK;
}
clab_status_t clab_huffman_encode(const uint8_t *input, size_t length, uint64_t max_input,
                                  size_t max_container, uint8_t *workspace,
                                  size_t workspace_capacity, uint8_t *output,
                                  size_t output_capacity, size_t *written) {
    if ((!input && length) || (!workspace && workspace_capacity) || !output || !written)
        return CLAB_STATUS_INVALID_ARGUMENT;
    encoder_plan_t p;
    clab_status_t st = plan(input, length, max_input, max_container, &p);
    if (st)
        return st;
    if (workspace_capacity < p.layout.payload_bytes || output_capacity < p.layout.total_bytes)
        return CLAB_STATUS_RESOURCE_LIMIT;
    clab_bit_writer_t writer;
    if (clab_bit_writer_init(&writer, workspace, p.layout.payload_bytes) != CLAB_STATUS_OK)
        return CLAB_STATUS_INTERNAL_ERROR;
    for (size_t i = 0; i < length; ++i)
        if (clab_bit_writer_sequence(&writer, p.codes[input[i]].bytes, p.codes[input[i]].length) !=
            CLAB_STATUS_OK)
            return CLAB_STATUS_INTERNAL_ERROR;
    size_t bits, bytes;
    if (clab_bit_writer_finish(&writer, &bits, &bytes) != CLAB_STATUS_OK ||
        (uint64_t)bits != p.metadata.payload_bits || bytes != p.layout.payload_bytes)
        return CLAB_STATUS_INTERNAL_ERROR;
    size_t result;
    st = clab_huf1_serialize(&p.metadata, workspace, bytes, max_input, output, output_capacity,
                             &result);
    if (st != CLAB_STATUS_OK)
        return st == CLAB_STATUS_RESOURCE_LIMIT ? st : CLAB_STATUS_INTERNAL_ERROR;
    *written = result;
    return CLAB_STATUS_OK;
}
