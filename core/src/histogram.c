#include "compression_lab/histogram.h"

#include <string.h>

clab_status_t clab_histogram_reset(clab_histogram_t *histogram)
{
    if (histogram == NULL) {
        return CLAB_STATUS_INVALID_ARGUMENT;
    }
    memset(histogram, 0, sizeof(*histogram));
    return CLAB_STATUS_OK;
}

clab_status_t clab_histogram_init(clab_histogram_t *histogram)
{
    return clab_histogram_reset(histogram);
}

clab_status_t clab_histogram_update(clab_histogram_t *histogram,
                                    const uint8_t *data, size_t length)
{
    uint64_t additions[256] = {0};

    if (histogram == NULL || (data == NULL && length != 0)) {
        return CLAB_STATUS_INVALID_ARGUMENT;
    }
    if (length > UINT64_MAX || (uint64_t)length > UINT64_MAX - histogram->total) {
        return CLAB_STATUS_RESOURCE_LIMIT;
    }
    for (size_t i = 0; i < length; ++i) {
        unsigned int symbol = data[i];
        if (additions[symbol] == UINT64_MAX - histogram->frequencies[symbol]) {
            return CLAB_STATUS_RESOURCE_LIMIT;
        }
        ++additions[symbol];
    }
    for (size_t i = 0; i < 256; ++i) {
        if (additions[i] != 0 && histogram->frequencies[i] == 0) {
            ++histogram->distinct;
        }
        histogram->frequencies[i] += additions[i];
    }
    histogram->total += (uint64_t)length;
    return CLAB_STATUS_OK;
}
