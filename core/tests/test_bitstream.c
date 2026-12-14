#include "compression_lab/bitstream.h"
#include "compression_lab/canonical_codes.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    clab_bit_writer_t w;
    clab_bit_reader_t r;
    uint8_t buffer[64], input[32], output[32], snapshot[64];
    size_t bits, bytes;
    unsigned bit;
    CHECK(clab_bit_writer_init(&w, NULL, 0) == CLAB_STATUS_OK);
    CHECK(clab_bit_writer_finish(&w, &bits, &bytes) == CLAB_STATUS_OK && bits == 0 && bytes == 0);
    CHECK(clab_bit_writer_bit(&w, 1) == CLAB_STATUS_RESOURCE_LIMIT && w.bits == 0);
    CHECK(clab_bit_reader_init(&r, NULL, 0, 0) == CLAB_STATUS_OK);
    bit = 9;
    CHECK(clab_bit_reader_bit(&r, &bit) == CLAB_STATUS_RESOURCE_LIMIT && bit == 9 && r.position == 0);
    CHECK(clab_bit_writer_init(NULL, buffer, 1) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_bit_writer_init(&w, NULL, 1) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_bit_writer_init(&w, buffer, SIZE_MAX) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_bit_reader_init(&r, buffer, 1, 9) == CLAB_STATUS_INVALID_ARGUMENT);
    memset(buffer, 0xff, sizeof(buffer));
    CHECK(clab_bit_writer_init(&w, buffer, sizeof(buffer)) == CLAB_STATUS_OK);
    uint8_t lengths[256] = {0};
    clab_canonical_code_t codes[256];
    lengths['A']=1; lengths['B']=3; lengths['R']=2; lengths['C']=4; lengths['D']=4;
    CHECK(clab_canonical_codes(lengths, codes) == CLAB_STATUS_OK);
    const char *text = "ABRACADABRA";
    for (size_t i = 0; i < 11; ++i) {
        unsigned symbol = (unsigned char)text[i];
        CHECK(clab_bit_writer_sequence(&w, codes[symbol].bytes, codes[symbol].length) == CLAB_STATUS_OK);
    }
    CHECK(clab_bit_writer_finish(&w, &bits, &bytes) == CLAB_STATUS_OK && bits == 23 && bytes == 3);
    CHECK(buffer[0] == 0x69 && buffer[1] == 0xcf && buffer[2] == 0x68);
    CHECK(clab_bit_reader_init(&r, buffer, bytes, bits) == CLAB_STATUS_OK);
    for (size_t i = 0; i < 11; ++i) {
        unsigned symbol = (unsigned char)text[i];
        CHECK(clab_bit_reader_sequence(&r, output, codes[symbol].length) == CLAB_STATUS_OK);
        CHECK(memcmp(output, codes[symbol].bytes, 32) == 0);
    }
    CHECK(clab_bit_reader_bit(&r, &bit) == CLAB_STATUS_RESOURCE_LIMIT && r.position == 23);
    const unsigned boundaries[] = {1,7,8,9,31,32,63,64,65,127,128,129,255};
    uint32_t seed = 7127;
    for (size_t trial = 0; trial < 200; ++trial) {
        unsigned count = boundaries[trial % (sizeof(boundaries)/sizeof(boundaries[0]))];
        for (size_t j = 0; j < 32; ++j) { seed = seed * 1664525U + 1013904223U; input[j] = (uint8_t)(seed >> 24); }
        memset(buffer, 0xff, sizeof(buffer));
        CHECK(clab_bit_writer_init(&w, buffer, (count + 7U) / 8U) == CLAB_STATUS_OK);
        CHECK(clab_bit_writer_sequence(&w, input, count) == CLAB_STATUS_OK);
        CHECK(clab_bit_writer_finish(&w, &bits, &bytes) == CLAB_STATUS_OK && bits == count);
        memcpy(snapshot, buffer, sizeof(buffer));
        CHECK(clab_bit_writer_bit(&w, 2) == CLAB_STATUS_INVALID_ARGUMENT && w.bits == count);
        CHECK(clab_bit_writer_sequence(&w, input, 256) == CLAB_STATUS_INVALID_ARGUMENT);
        unsigned extra = (unsigned)(bytes * 8 - bits + 1);
        CHECK(clab_bit_writer_sequence(&w, input, extra) == CLAB_STATUS_RESOURCE_LIMIT);
        CHECK(w.bits == count && memcmp(buffer, snapshot, sizeof(buffer)) == 0);
        CHECK(clab_bit_reader_init(&r, buffer, bytes, bits) == CLAB_STATUS_OK);
        CHECK(clab_bit_reader_sequence(&r, output, count) == CLAB_STATUS_OK);
        for (unsigned j = 0; j < count; ++j)
            CHECK((((unsigned)output[j/8] ^ (unsigned)input[j/8]) & (1U << (7U-j%8U))) == 0);
        for (unsigned j = count; j < 256; ++j)
            CHECK(((unsigned)output[j/8] & (1U << (7U-j%8U))) == 0);
        memcpy(input, output, 32);
        CHECK(clab_bit_reader_sequence(&r, output, 1) == CLAB_STATUS_RESOURCE_LIMIT);
        CHECK(r.position == bits && memcmp(input, output, 32) == 0);
    }
    CHECK(clab_bit_writer_init(&w, buffer, 1) == CLAB_STATUS_OK);
    CHECK(clab_bit_writer_bit(&w, 1) == CLAB_STATUS_OK);
    CHECK(clab_bit_writer_bit(&w, 0) == CLAB_STATUS_OK && buffer[0] == 0x80);
    CHECK(clab_bit_reader_init(&r, buffer, 1, 2) == CLAB_STATUS_OK);
    CHECK(clab_bit_reader_bit(&r, &bit) == CLAB_STATUS_OK && bit == 1);
    CHECK(clab_bit_reader_bit(&r, &bit) == CLAB_STATUS_OK && bit == 0);
    return 0;
}
