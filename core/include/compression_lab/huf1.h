#ifndef COMPRESSION_LAB_HUF1_H
#define COMPRESSION_LAB_HUF1_H
#include "compression_lab/status.h"
#include <stddef.h>
#include <stdint.h>
#define CLAB_HUF1_FIXED_HEADER_SIZE 28u
typedef struct clab_huf1_metadata {
  uint64_t original_size, payload_bits;
  uint32_t crc32;
  uint8_t lengths[256];
} clab_huf1_metadata_t;
typedef struct clab_huf1_layout {
  uint16_t symbol_count;
  size_t header_bytes, payload_bytes, total_bytes;
} clab_huf1_layout_t;
typedef struct clab_huf1_view {
  clab_huf1_metadata_t metadata;
  clab_huf1_layout_t layout;
  const uint8_t *payload;
} clab_huf1_view_t;
/* All input and output objects and spans must be disjoint and remain valid.
 * Parse borrows the source payload; keep the source alive and unchanged.
 * NULL payload is permitted only when its byte count is zero. All other
 * pointers are required. On failure all caller-owned outputs are unchanged.
 * A successful parse validates structure, not decoded data or its CRC.
 * A zero output limit accepts only an empty original. Measure validates only
 * metadata; serialize and parse also validate payload length and padding.
 * Invalid arguments return INVALID_ARGUMENT; invalid wire data or metadata
 * returns MALFORMED_INPUT; output and representability limits return
 * RESOURCE_LIMIT. Empty payload views use NULL. Existing output bytes beyond
 * the serialized member are untouched. No output initialization is needed.
 * Work is bounded by the canonical generator plus payload bytes for singleton
 * validation and serialization. Storage is bounded and no allocation occurs. */
clab_status_t clab_huf1_measure(const clab_huf1_metadata_t *metadata,
                                uint64_t max_output_bytes,
                                clab_huf1_layout_t *layout);
clab_status_t clab_huf1_serialize(const clab_huf1_metadata_t *metadata,
                                  const uint8_t *payload, size_t payload_bytes,
                                  uint64_t max_output_bytes, uint8_t *dst,
                                  size_t capacity, size_t *written);
clab_status_t clab_huf1_parse(const uint8_t *src, size_t src_bytes,
                              uint64_t max_output_bytes,
                              clab_huf1_view_t *view);
#endif
