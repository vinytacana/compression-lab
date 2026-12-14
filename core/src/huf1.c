#include "compression_lab/huf1.h"
#include "compression_lab/canonical_codes.h"
#include <string.h>

static const uint8_t huf1_magic[4] = {0x48u, 0x55u, 0x46u, 0x31u};

static uint64_t read_le(const uint8_t *p, unsigned n) {
  uint64_t v = 0;
  for (unsigned i = 0; i < n; ++i)
    v |= (uint64_t)p[i] << (8u * i);
  return v;
}
static void write_le(uint8_t *p, uint64_t v, unsigned n) {
  for (unsigned i = 0; i < n; ++i)
    p[i] = (uint8_t)(v >> (8u * i));
}
clab_status_t clab_huf1_measure(const clab_huf1_metadata_t *m, uint64_t limit,
                                clab_huf1_layout_t *out) {
  if (!m || !out)
    return CLAB_STATUS_INVALID_ARGUMENT;
  clab_canonical_code_t codes[256];
  unsigned k = 0, min = 256, max = 0;
  uint64_t sum = 0;
  for (unsigned i = 0; i < 256; i++) {
    unsigned l = m->lengths[i];
    if (l) {
      k++;
      sum += l;
      if (l < min)
        min = l;
      if (l > max)
        max = l;
    }
  }
  if ((m->original_size == 0) != (k == 0) ||
      (k == 0 && (m->payload_bits || m->crc32)) ||
      (uint64_t)k > m->original_size)
    return CLAB_STATUS_MALFORMED_INPUT;
  if (clab_canonical_codes(m->lengths, codes) != CLAB_STATUS_OK)
    return CLAB_STATUS_MALFORMED_INPUT;
  if (k == 1 && m->payload_bits != m->original_size)
    return CLAB_STATUS_MALFORMED_INPUT;
  if (k >= 2) {
    if (m->payload_bits < sum)
      return CLAB_STATUS_MALFORMED_INPUT;
    uint64_t t = m->payload_bits - sum, r = m->original_size - k;
    if (r > t / min || r < t / max + (uint64_t)(t % max != 0))
      return CLAB_STATUS_MALFORMED_INPUT;
  }
  uint64_t p = m->payload_bits / 8u + (uint64_t)(m->payload_bits % 8u != 0);
  size_t h = 28u + 2u * k;
  if (m->original_size > limit || (uintmax_t)m->original_size > SIZE_MAX ||
      (uintmax_t)m->payload_bits > SIZE_MAX || (uintmax_t)p > SIZE_MAX / 8u ||
      (uintmax_t)p > SIZE_MAX - h)
    return CLAB_STATUS_RESOURCE_LIMIT;
  clab_huf1_layout_t result = {(uint16_t)k, h, (size_t)p, h + (size_t)p};
  *out = result;
  return CLAB_STATUS_OK;
}
static clab_status_t payload_check(const clab_huf1_metadata_t *m,
                                   const clab_huf1_layout_t *l,
                                   const uint8_t *p, size_t n) {
  if (n != l->payload_bytes)
    return CLAB_STATUS_MALFORMED_INPUT;
  unsigned r = (unsigned)(m->payload_bits % 8u);
  if (r && (p[n - 1] & ((1u << (8u - r)) - 1u)))
    return CLAB_STATUS_MALFORMED_INPUT;
  if (l->symbol_count == 1)
    for (size_t i = 0; i < n; i++)
      if (p[i])
        return CLAB_STATUS_MALFORMED_INPUT;
  return CLAB_STATUS_OK;
}
clab_status_t clab_huf1_serialize(const clab_huf1_metadata_t *m,
                                  const uint8_t *p, size_t n, uint64_t limit,
                                  uint8_t *dst, size_t cap, size_t *written) {
  if (!m || (!p && n) || !dst || !written)
    return CLAB_STATUS_INVALID_ARGUMENT;
  clab_huf1_layout_t l;
  clab_status_t st = clab_huf1_measure(m, limit, &l);
  if (st)
    return st;
  st = payload_check(m, &l, p, n);
  if (st)
    return st;
  if (cap < l.total_bytes)
    return CLAB_STATUS_RESOURCE_LIMIT;
  memcpy(dst, huf1_magic, sizeof huf1_magic);
  dst[4] = dst[5] = 0;
  write_le(dst + 6, m->original_size, 8);
  write_le(dst + 14, m->payload_bits, 8);
  write_le(dst + 22, l.symbol_count, 2);
  write_le(dst + 24, m->crc32, 4);
  size_t at = 28;
  for (unsigned i = 0; i < 256; i++)
    if (m->lengths[i]) {
      dst[at++] = (uint8_t)i;
      dst[at++] = m->lengths[i];
    }
  if (n)
    memcpy(dst + at, p, n);
  *written = l.total_bytes;
  return CLAB_STATUS_OK;
}
clab_status_t clab_huf1_parse(const uint8_t *src, size_t n, uint64_t limit,
                              clab_huf1_view_t *out) {
  if (!src || !out)
    return CLAB_STATUS_INVALID_ARGUMENT;
  if (n < 28 || memcmp(src, huf1_magic, sizeof huf1_magic) || src[4] || src[5])
    return CLAB_STATUS_MALFORMED_INPUT;
  uint64_t k = read_le(src + 22, 2);
  if (k > 256 || n < 28u + 2u * (size_t)k)
    return CLAB_STATUS_MALFORMED_INPUT;
  clab_huf1_view_t v = {0};
  v.metadata.original_size = read_le(src + 6, 8);
  v.metadata.payload_bits = read_le(src + 14, 8);
  v.metadata.crc32 = (uint32_t)read_le(src + 24, 4);
  int previous = -1;
  for (size_t i = 0; i < (size_t)k; i++) {
    unsigned sym = src[28u + 2u * i], len = src[29u + 2u * i];
    if ((int)sym <= previous || !len)
      return CLAB_STATUS_MALFORMED_INPUT;
    previous = (int)sym;
    v.metadata.lengths[sym] = (uint8_t)len;
  }
  clab_status_t st = clab_huf1_measure(&v.metadata, limit, &v.layout);
  if (st)
    return st;
  if (n - v.layout.header_bytes != v.layout.payload_bytes)
    return CLAB_STATUS_MALFORMED_INPUT;
  v.payload = v.layout.payload_bytes ? src + v.layout.header_bytes : NULL;
  st = payload_check(&v.metadata, &v.layout, v.payload, v.layout.payload_bytes);
  if (st)
    return st;
  *out = v;
  return CLAB_STATUS_OK;
}
