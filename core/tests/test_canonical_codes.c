#include "compression_lab/canonical_codes.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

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
            CHECK(((codes[i].bytes[j/8] >> (7-j%8)) & 1U) == (j+1<len ? 1U : 0U));
        for (unsigned j=len;j<256;++j) CHECK(((codes[i].bytes[j/8] >> (7-j%8)) & 1U)==0);
    }
    memcpy(saved,codes,sizeof(codes));
    memset(lengths,0,sizeof(lengths)); lengths[0]=2;
    CHECK(clab_canonical_codes(lengths,codes)==CLAB_STATUS_MALFORMED_INPUT);
    CHECK(memcmp(saved,codes,sizeof(codes))==0);
    lengths[0]=1; CHECK(clab_canonical_codes(lengths,codes)==CLAB_STATUS_OK && codes[0].bytes[0]==0);
    lengths[1]=1; lengths[2]=1;
    CHECK(clab_canonical_codes(lengths,codes)==CLAB_STATUS_MALFORMED_INPUT);
    return 0;
}
