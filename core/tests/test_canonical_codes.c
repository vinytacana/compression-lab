#include "compression_lab/canonical_codes.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static int same_codes(const clab_canonical_code_t *a, const clab_canonical_code_t *b)
{
    for (size_t i = 0; i < 256; ++i) {
        if (a[i].length != b[i].length || memcmp(a[i].bytes, b[i].bytes, 32) != 0) return 0;
    }
    return 1;
}

int main(void)
{
    uint8_t lengths[256] = {0};
    clab_canonical_code_t codes[256], saved[256];
    CHECK(clab_canonical_codes(NULL, codes) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_canonical_codes(lengths, NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_canonical_codes(lengths, codes) == CLAB_STATUS_OK);
    lengths['A']=1; lengths['R']=2; lengths['B']=3; lengths['C']=4; lengths['D']=4;
    CHECK(clab_canonical_codes(lengths, codes) == CLAB_STATUS_OK);
    CHECK(codes['A'].bytes[0]==0 && codes['R'].bytes[0]==0x80 && codes['B'].bytes[0]==0xc0);
    CHECK(codes['C'].bytes[0]==0xe0 && codes['D'].bytes[0]==0xf0);
    memset(lengths, 8, sizeof(lengths));
    CHECK(clab_canonical_codes(lengths, codes) == CLAB_STATUS_OK);
    for (size_t i=0;i<256;++i) {
        CHECK(codes[i].length==8 && codes[i].bytes[0]==i);
        for (size_t j=1;j<32;++j) CHECK(codes[i].bytes[j]==0);
    }
    for (size_t i=0;i<254;++i) lengths[i]=(uint8_t)(i+1);
    lengths[254]=255; lengths[255]=255;
    CHECK(clab_canonical_codes(lengths, codes) == CLAB_STATUS_OK);
    for (size_t i=0;i<31;++i) CHECK(codes[255].bytes[i]==255);
    CHECK(codes[255].bytes[31]==254);
    for (size_t i=0;i<255;++i) {
        unsigned len=lengths[i];
        for (unsigned j=0;j<len;++j)
            CHECK((((unsigned)codes[i].bytes[j/8] >> (7U-j%8U)) & 1U) == (j+1<len ? 1U : 0U));
        for (unsigned j=len;j<256;++j) CHECK((((unsigned)codes[i].bytes[j/8] >> (7U-j%8U)) & 1U)==0);
    }
    memcpy(saved,codes,sizeof(codes));
    memset(lengths,0,sizeof(lengths)); lengths[0]=2;
    CHECK(clab_canonical_codes(lengths,codes)==CLAB_STATUS_MALFORMED_INPUT);
    CHECK(same_codes(saved, codes));
    lengths[0]=1; CHECK(clab_canonical_codes(lengths,codes)==CLAB_STATUS_OK && codes[0].bytes[0]==0);
    lengths[1]=1; lengths[2]=1;
    CHECK(clab_canonical_codes(lengths,codes)==CLAB_STATUS_MALFORMED_INPUT);

    /* Long incomplete and oversubscribed distributions retain the output. */
    memset(lengths, 0, sizeof(lengths));
    lengths[0] = 1; lengths[1] = 255;
    memcpy(saved, codes, sizeof(codes));
    CHECK(clab_canonical_codes(lengths, codes) == CLAB_STATUS_MALFORMED_INPUT);
    CHECK(same_codes(saved, codes));
    for (size_t i = 0; i < 254; ++i) lengths[i] = (uint8_t)(i + 1);
    lengths[254] = 255; lengths[255] = 255;
    lengths[254] = 254;
    CHECK(clab_canonical_codes(lengths, codes) == CLAB_STATUS_MALFORMED_INPUT);
    CHECK(same_codes(saved, codes));

    /* Split leaves to create deterministic complete tables, then verify prefix
       freedom, ordering and normalized unused bits independently. */
    uint32_t seed = 24681357;
    for (size_t trial = 0; trial < 150; ++trial) {
        memset(lengths, 0, sizeof(lengths));
        lengths[0] = 1; lengths[1] = 1;
        size_t count = 2 + trial % 100;
        for (size_t i = 2; i < count; ++i) {
            seed = seed * 1664525U + 1013904223U;
            size_t chosen = seed % i;
            ++lengths[chosen];
            lengths[i] = lengths[chosen];
        }
        CHECK(clab_canonical_codes(lengths, codes) == CLAB_STATUS_OK);
        for (size_t i = 0; i < 256; ++i) {
            CHECK(codes[i].length == lengths[i]);
            for (unsigned bit = lengths[i]; bit < 256; ++bit)
                CHECK((((unsigned)codes[i].bytes[bit / 8] >> (7U - bit % 8U)) & 1U) == 0);
            if (lengths[i] == 0) continue;
            for (size_t j = 0; j < 256; ++j) {
                if (i == j || lengths[j] == 0) continue;
                unsigned shorter = lengths[i] < lengths[j] ? lengths[i] : lengths[j];
                unsigned k = 0;
                while (k < shorter &&
                       ((codes[i].bytes[k / 8] ^ codes[j].bytes[k / 8]) &
                        (1U << (7 - k % 8))) == 0) ++k;
                CHECK(k < shorter);
                if (lengths[i] < lengths[j] || (lengths[i] == lengths[j] && i < j))
                    CHECK(memcmp(codes[i].bytes, codes[j].bytes, 32) < 0);
            }
        }
    }
    return 0;
}
