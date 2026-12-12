#include "output_bus.h"
#include "ranc_status.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

void output_bus_init(output_bus *b)
{
    if (b != NULL) {
        memset(b, 0, sizeof(*b));
    }
}

void output_bus_free(output_bus *b)
{
    if (b == NULL) {
        return;
    }
    free(b->ids);
    memset(b, 0, sizeof(*b));
}

int output_bus_push(output_bus *b, uint32_t spike_id)
{
    if (b == NULL) {
        return RANC_ERR_ARG;
    }
    if (b->len == b->cap) {
        size_t new_cap = b->cap == 0 ? 16u : b->cap * 2u;
        uint32_t *p = (uint32_t *)realloc(b->ids, new_cap * sizeof(uint32_t));
        if (p == NULL) {
            return RANC_ERR_CAPACITY;
        }
        b->ids = p;
        b->cap = new_cap;
    }
    b->ids[b->len++] = spike_id;
    return RANC_OK;
}

size_t output_bus_count(const output_bus *b)
{
    return b == NULL ? 0u : b->len;
}

int output_bus_flush(output_bus *b, uint64_t tick, FILE *fp)
{
    size_t i;
    if (b == NULL) {
        return RANC_ERR_ARG;
    }
    if (fp != NULL) {
        fprintf(fp, "%" PRIu64 ":", tick);
        for (i = 0; i < b->len; i++) {
            fprintf(fp, " %" PRIu32, b->ids[i]);
        }
        fputc('\n', fp);
        if (ferror(fp)) {
            b->len = 0;
            return RANC_ERR_IO;
        }
    }
    b->len = 0;
    return RANC_OK;
}
