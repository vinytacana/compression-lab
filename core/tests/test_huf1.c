#include "compression_lab/bitstream.h"
#include "compression_lab/canonical_codes.h"
#include "compression_lab/huf1.h"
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
static const uint8_t golden[] = {
    0x48, 0x55, 0x46, 0x31, 0,    0, 11,   0, 0,    0, 0,    0,    0,    0,
    23,   0,    0,    0,    0,    0, 0,    0, 5,    0, 0x5f, 0x6b, 0xe9, 0x9a,
    0x41, 1,    0x42, 3,    0x43, 4, 0x44, 4, 0x52, 2, 0x69, 0xcf, 0x68};
int main(void) {
  clab_huf1_view_t v;
  clab_huf1_layout_t layout;
  uint8_t out[900], tmp[900];
  size_t written = 0;
  CHECK(clab_huf1_parse(golden, sizeof golden, 11, &v) == CLAB_STATUS_OK);
  CHECK(v.metadata.original_size == 11 && v.metadata.payload_bits == 23 &&
        v.metadata.crc32 == 0x9ae96b5fu && v.layout.symbol_count == 5);
  CHECK(clab_huf1_measure(&v.metadata, 11, &layout) == CLAB_STATUS_OK &&
        layout.total_bytes == sizeof golden);
  CHECK(clab_huf1_serialize(&v.metadata, v.payload, v.layout.payload_bytes, 11,
                            out, sizeof out, &written) == CLAB_STATUS_OK);
  CHECK(written == sizeof golden && !memcmp(out, golden, written));
  memcpy(tmp + 1, golden, sizeof golden);
  CHECK(clab_huf1_parse(tmp + 1, sizeof golden, 11, &v) == CLAB_STATUS_OK);
  CHECK(v.payload == tmp + 1 + 38);
  CHECK(clab_huf1_serialize(&v.metadata, v.payload, v.layout.payload_bytes, 11,
                            out, sizeof golden, &written) == CLAB_STATUS_OK);
  CHECK(written == sizeof golden && memcmp(out, golden, written) == 0);
  for (size_t i = 0; i < sizeof golden; i++)
    CHECK(clab_huf1_parse(golden, i, 11, &v) == CLAB_STATUS_MALFORMED_INPUT);
  memcpy(tmp, golden, sizeof golden);
  tmp[40] |= 1;
  CHECK(clab_huf1_parse(tmp, sizeof golden, 11, &v) ==
        CLAB_STATUS_MALFORMED_INPUT);
  memcpy(tmp, golden, sizeof golden);
  tmp[30] = tmp[28];
  CHECK(clab_huf1_parse(tmp, sizeof golden, 11, &v) ==
        CLAB_STATUS_MALFORMED_INPUT);
  CHECK(clab_huf1_parse(golden, sizeof golden, 10, &v) ==
        CLAB_STATUS_RESOURCE_LIMIT);
  clab_huf1_metadata_t empty = {0};
  CHECK(clab_huf1_serialize(&empty, NULL, 0, 0, out, sizeof out, &written) ==
            CLAB_STATUS_OK &&
        written == 28);
  CHECK(clab_huf1_parse(out, written, 0, &v) == CLAB_STATUS_OK &&
        v.payload == NULL);
  /* Reject malformed members while preserving the caller's view. */
  clab_huf1_view_t sentinel, snapshot;
  memset(&sentinel, 0xa5, sizeof sentinel);
  memcpy(&snapshot, &sentinel, sizeof sentinel);
  for (size_t pos = 0; pos < 6; ++pos) {
    memcpy(tmp, golden, sizeof golden);
    tmp[pos] ^= 1u;
    CHECK(clab_huf1_parse(tmp, sizeof golden, 11, &sentinel) ==
          CLAB_STATUS_MALFORMED_INPUT);
    CHECK(memcmp(&sentinel, &snapshot, sizeof sentinel) == 0);
  }
  memcpy(tmp, golden, sizeof golden);
  tmp[22] = 1;
  tmp[23] = 1;
  CHECK(clab_huf1_parse(tmp, sizeof golden, 11, &sentinel) ==
        CLAB_STATUS_MALFORMED_INPUT);
  memcpy(tmp, golden, sizeof golden);
  tmp[29] = 0;
  CHECK(clab_huf1_parse(tmp, sizeof golden, 11, &sentinel) ==
        CLAB_STATUS_MALFORMED_INPUT);
  memcpy(tmp, golden, sizeof golden);
  tmp[28] = 0x50;
  CHECK(clab_huf1_parse(tmp, sizeof golden, 11, &sentinel) ==
        CLAB_STATUS_MALFORMED_INPUT);
  memcpy(tmp, golden, sizeof golden);
  tmp[sizeof golden] = 0;
  CHECK(clab_huf1_parse(tmp, sizeof golden + 1, 11, &sentinel) ==
        CLAB_STATUS_MALFORMED_INPUT);
  CHECK(memcmp(&sentinel, &snapshot, sizeof sentinel) == 0);
  CHECK(clab_huf1_parse(NULL, 0, 0, &sentinel) == CLAB_STATUS_INVALID_ARGUMENT);
  CHECK(clab_huf1_measure(NULL, 0, &layout) == CLAB_STATUS_INVALID_ARGUMENT);
  CHECK(clab_huf1_parse(golden, sizeof golden, 11, &v) == CLAB_STATUS_OK);
  memset(out, 0xa5, sizeof out);
  memcpy(tmp, out, sizeof out);
  written = 123;
  CHECK(clab_huf1_serialize(&v.metadata, v.payload, v.layout.payload_bytes, 11,
                            out, 40, &written) == CLAB_STATUS_RESOURCE_LIMIT);
  CHECK(written == 123 && memcmp(out, tmp, sizeof out) == 0);
  CHECK(clab_huf1_serialize(&v.metadata, v.payload, 2, 11, out, sizeof out,
                            &written) == CLAB_STATUS_MALFORMED_INPUT);
  CHECK(written == 123 && memcmp(out, tmp, sizeof out) == 0);
  clab_huf1_metadata_t bad = {0};
  bad.crc32 = 1;
  CHECK(clab_huf1_measure(&bad, UINT64_MAX, &layout) ==
        CLAB_STATUS_MALFORMED_INPUT);
  bad.crc32 = 0;
  bad.original_size = 1;
  bad.payload_bits = 1;
  bad.lengths[0] = 2;
  CHECK(clab_huf1_measure(&bad, UINT64_MAX, &layout) ==
        CLAB_STATUS_MALFORMED_INPUT);
  bad.lengths[0] = 1;
  bad.original_size = UINT64_MAX;
  bad.payload_bits = UINT64_MAX;
  CHECK(clab_huf1_measure(&bad, UINT64_MAX, &layout) ==
        CLAB_STATUS_RESOURCE_LIMIT);
  bad.original_size = 2;
  bad.payload_bits = 2;
  bad.lengths[1] = 1;
  CHECK(clab_huf1_measure(&bad, UINT64_MAX, &layout) == CLAB_STATUS_OK);
  bad.lengths[2] = 1;
  bad.original_size = 3;
  bad.payload_bits = 3;
  CHECK(clab_huf1_measure(&bad, UINT64_MAX, &layout) ==
        CLAB_STATUS_MALFORMED_INPUT);
  bad.lengths[0] = 2;
  bad.lengths[1] = 2;
  bad.lengths[2] = 0;
  bad.original_size = 2;
  bad.payload_bits = 4;
  CHECK(clab_huf1_measure(&bad, UINT64_MAX, &layout) ==
        CLAB_STATUS_MALFORMED_INPUT);
  /* Construct the reference payload using the canonical and bitstream APIs. */
  clab_canonical_code_t codes[256];
  clab_bit_writer_t writer;
  uint8_t packed[3];
  size_t bits = 0, bytes = 0;
  CHECK(clab_huf1_parse(golden, sizeof golden, 11, &v) == CLAB_STATUS_OK);
  CHECK(clab_canonical_codes(v.metadata.lengths, codes) == CLAB_STATUS_OK);
  CHECK(clab_bit_writer_init(&writer, packed, sizeof packed) == CLAB_STATUS_OK);
  const uint8_t text[] = {65, 66, 82, 65, 67, 65, 68, 65, 66, 82, 65};
  for (size_t i = 0; i < sizeof text; ++i)
    CHECK(clab_bit_writer_sequence(&writer, codes[text[i]].bytes,
                                   codes[text[i]].length) == CLAB_STATUS_OK);
  CHECK(clab_bit_writer_finish(&writer, &bits, &bytes) == CLAB_STATUS_OK);
  CHECK(bits == 23 && bytes == 3 && memcmp(packed, golden + 38, 3) == 0);
  memset(&bad, 0, sizeof bad);
  bad.original_size = 4;
  bad.lengths[0] = 1;
  bad.lengths[1] = 2;
  bad.lengths[2] = 2;
  bad.payload_bits = 5;
  CHECK(clab_huf1_measure(&bad, UINT64_MAX, &layout) ==
        CLAB_STATUS_MALFORMED_INPUT);
  bad.payload_bits = 6;
  CHECK(clab_huf1_measure(&bad, UINT64_MAX, &layout) == CLAB_STATUS_OK);
  bad.payload_bits = 7;
  CHECK(clab_huf1_measure(&bad, UINT64_MAX, &layout) == CLAB_STATUS_OK);
  bad.payload_bits = 8;
  CHECK(clab_huf1_measure(&bad, UINT64_MAX, &layout) ==
        CLAB_STATUS_MALFORMED_INPUT);
  memset(&bad, 0, sizeof bad);
  bad.original_size = 9;
  bad.payload_bits = 9;
  bad.lengths[65] = 1;
  const uint8_t invalid_single[] = {0x80, 0};
  CHECK(clab_huf1_serialize(&bad, invalid_single, 2, UINT64_MAX, out,
                            sizeof out,
                            &written) == CLAB_STATUS_MALFORMED_INPUT);
  CHECK(written == 123 && memcmp(out, tmp, sizeof out) == 0);
  return 0;
}
