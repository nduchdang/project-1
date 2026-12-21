
#ifndef RANC_OUTPUT_COLLECTOR_H
#define RANC_OUTPUT_COLLECTOR_H

#include <stddef.h>
#include <stdint.h>

#include "output_bus.h"
#include "tensor.h"

/*
 * Output Collector
 * ----------------
 * Thu thap spike tu OutputBus qua nhieu tick.
 *
 * Moi output neuron chi duoc dem toi da 1 spike / tick.
 * Spike o cac tick khac nhau duoc tich luy.
 */

typedef struct {
    uint32_t *spike_counts;  /* [num_outputs] */
    uint8_t *seen;           /* Chong dem trung trong mot tick */

    size_t num_outputs;

    uint64_t total_spikes;
    uint64_t last_tick;

    uint32_t sample_id;

    int has_last_tick;
} output_collector;


/* Khoi tao collector. */
int output_collector_init(output_collector *collector,
                          size_t num_outputs);

/* Reset bo dem khi bat dau sample moi. */
int output_collector_reset(output_collector *collector,
                           uint32_t sample_id);

/*
 * Thu thap spike trong OutputBus cua mot tick.
 *
 * - Kiem tra output ID.
 * - Khong dem trung ID trong cung tick.
 * - Tich luy spike count.
 * - Tick phai tang dan.
 *
 * Ham khong xoa du lieu trong OutputBus.
 * Goi output_bus_flush() sau khi thu thap neu can.
 */
int output_collector_collect_tick(
    output_collector *collector,
    const output_bus *bus,
    uint64_t tick
);

/* Tao Tensor FLOAT32 co shape [num_outputs]. */
int output_collector_to_tensor(
    const output_collector *collector,
    Tensor **output
);

/* Giai phong bo nho. */
void output_collector_free(output_collector *collector);

#endif
