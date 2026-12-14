#include "compression_lab/histogram.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static int invariant(const clab_histogram_t *h)
{
    uint64_t sum = 0;
    size_t distinct = 0;
    for (size_t i = 0; i < 256; ++i) {
        sum += h->frequencies[i];
        distinct += h->frequencies[i] != 0 ? 1U : 0U;
    }
    return sum == h->total && distinct == h->distinct;
}

int main(void)
{
    clab_histogram_t h, single_pass;
    unsigned char before[sizeof(h)];
    uint8_t bytes[4096];
    uint32_t seed = 1234567;
    uint64_t expected[256] = {0};
    CHECK(clab_histogram_init(NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_histogram_reset(NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_histogram_init(&h) == CLAB_STATUS_OK);
    CHECK(clab_histogram_update(&h, NULL, 0) == CLAB_STATUS_OK);
    CHECK(invariant(&h) && h.total == 0 && h.distinct == 0);
    CHECK(clab_histogram_update(NULL, bytes, 1) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_histogram_update(&h, NULL, 1) == CLAB_STATUS_INVALID_ARGUMENT);
    bytes[0] = 42;
    CHECK(clab_histogram_update(&h, bytes, 1) == CLAB_STATUS_OK);
    CHECK(h.total == 1 && h.distinct == 1 && h.frequencies[42] == 1 && invariant(&h));
    memset(bytes, 42, 32);
    CHECK(clab_histogram_update(&h, bytes, 32) == CLAB_STATUS_OK);
    CHECK(h.total == 33 && h.distinct == 1 && h.frequencies[42] == 33 && invariant(&h));
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    CHECK(clab_histogram_update(&h, (const uint8_t *)"ABRACADABRA", 11) == CLAB_STATUS_OK);
    CHECK(h.frequencies['A'] == 5 && h.frequencies['B'] == 2 && h.frequencies['R'] == 2);
    CHECK(h.frequencies['C'] == 1 && h.frequencies['D'] == 1 && invariant(&h));
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    for (size_t i = 0; i < 256; ++i) bytes[i] = (uint8_t)i;
    CHECK(clab_histogram_update(&h, bytes, 256) == CLAB_STATUS_OK);
    CHECK(h.distinct == 256 && invariant(&h));
    for (size_t i = 0; i < 256; ++i) CHECK(h.frequencies[i] == 1);
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        seed = seed * 1664525U + 1013904223U;
        bytes[i] = (uint8_t)(seed >> 24);
        ++expected[bytes[i]];
    }
    CHECK(clab_histogram_update(&h, bytes, 1234) == CLAB_STATUS_OK);
    CHECK(clab_histogram_update(&h, bytes + 1234, sizeof(bytes) - 1234) == CLAB_STATUS_OK);
    CHECK(clab_histogram_init(&single_pass) == CLAB_STATUS_OK);
    CHECK(clab_histogram_update(&single_pass, bytes, sizeof(bytes)) == CLAB_STATUS_OK);
    CHECK(h.total == single_pass.total && h.distinct == single_pass.distinct);
    for (size_t i = 0; i < 256; ++i) {
        CHECK(h.frequencies[i] == expected[i]);
        CHECK(h.frequencies[i] == single_pass.frequencies[i]);
    }
    CHECK(invariant(&h));
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    { const uint8_t sample[] = {0, 0, 0xc3, 0xa9, 0xff};
      CHECK(clab_histogram_update(&h, sample, sizeof(sample)) == CLAB_STATUS_OK);
      CHECK(h.frequencies[0] == 2 && h.frequencies[0xc3] == 1 && h.frequencies[0xa9] == 1 && h.frequencies[0xff] == 1 && invariant(&h)); }
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    h.frequencies[7] = UINT64_MAX - 2;
    h.total = UINT64_MAX - 2;
    h.distinct = 1;
    CHECK(invariant(&h));
    bytes[0] = 7;
    bytes[1] = 8;
    CHECK(clab_histogram_update(&h, bytes, 2) == CLAB_STATUS_OK);
    CHECK(h.total == UINT64_MAX && h.frequencies[7] == UINT64_MAX - 1);
    CHECK(h.frequencies[8] == 1 && h.distinct == 2 && invariant(&h));
    memcpy(before, &h, sizeof(h));
    CHECK(clab_histogram_update(&h, bytes, 1) == CLAB_STATUS_RESOURCE_LIMIT);
    CHECK(memcmp(&h, before, sizeof(h)) == 0);
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    h.frequencies[7] = UINT64_MAX; h.total = UINT64_MAX; h.distinct = 1;
    memcpy(before, &h, sizeof(h)); bytes[0] = 7;
    CHECK(clab_histogram_update(&h, bytes, 1) == CLAB_STATUS_RESOURCE_LIMIT);
    CHECK(memcmp(&h, before, sizeof(h)) == 0);
    /* Synthetic inconsistent state exercises the defensive per-symbol overflow check.
       A valid histogram reaches the total limit before a counter can overflow. */
    h.total = 0; memcpy(before, &h, sizeof(h));
    CHECK(clab_histogram_update(&h, bytes, 1) == CLAB_STATUS_RESOURCE_LIMIT);
    CHECK(memcmp(&h, before, sizeof(h)) == 0);
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK && invariant(&h));
    return 0;
}
