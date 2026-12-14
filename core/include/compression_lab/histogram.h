#ifndef COMPRESSION_LAB_HISTOGRAM_H
#define COMPRESSION_LAB_HISTOGRAM_H

#include <stddef.h>
#include <stdint.h>
#include "compression_lab/status.h"

/* Initialize before use and do not modify fields directly. */
typedef struct clab_histogram {
    uint64_t frequencies[256];
    uint64_t total;
    size_t distinct;
} clab_histogram_t;

/* Both functions return INVALID_ARGUMENT for a null histogram. */
clab_status_t clab_histogram_init(clab_histogram_t *histogram);
clab_status_t clab_histogram_reset(clab_histogram_t *histogram);

/*
 * Count bytes incrementally. A null buffer is valid only when length is zero.
 * Overflow returns RESOURCE_LIMIT without changing the histogram.
 * Time is O(length + 256), auxiliary storage is O(1).
 */
clab_status_t clab_histogram_update(clab_histogram_t *histogram,
                                    const uint8_t *data, size_t length);

#endif
