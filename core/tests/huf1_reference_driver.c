#include "compression_lab/huf1.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  uint8_t input[8192], output[8192];
  size_t n = fread(input, 1, sizeof input, stdin), written = 0;
  if (ferror(stdin) || fgetc(stdin) != EOF || ferror(stdin)) return 8;
  clab_huf1_view_t view, before;
  memset(&view, 0xa5, sizeof view);
  memcpy(&before, &view, sizeof view);
  clab_status_t status = clab_huf1_parse(input, n, 1000000, &view);
  if (status != CLAB_STATUS_OK) {
    if (memcmp(&before, &view, sizeof view) != 0)
      return 2;
    return status == CLAB_STATUS_MALFORMED_INPUT ? 3 :
           status == CLAB_STATUS_RESOURCE_LIMIT ? 6 : 9;
  }
  if (clab_huf1_serialize(&view.metadata, view.payload,
                          view.layout.payload_bytes, 1000000, output,
                          sizeof output, &written) != CLAB_STATUS_OK)
    return 4;
  if (fwrite(output, 1, written, stdout) != written)
    return 5;
  return 0;
}
