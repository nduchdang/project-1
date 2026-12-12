#ifndef RANC_OUTPUT_BUS_H
#define RANC_OUTPUT_BUS_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Gom cac spike dau ra trong mot tick. Cuoi tick goi output_bus_flush()
 * de in mot dong "<tick>: id id id" roi xoa bo dem. */
typedef struct {
    uint32_t *ids;
    size_t len;
    size_t cap;
} output_bus;

void output_bus_init(output_bus *b);
void output_bus_free(output_bus *b);

int    output_bus_push(output_bus *b, uint32_t spike_id);
size_t output_bus_count(const output_bus *b);

/* In dong cua tick ra fp (fp co the NULL: chi xoa), roi xoa bo dem. */
int output_bus_flush(output_bus *b, uint64_t tick, FILE *fp);

#endif
