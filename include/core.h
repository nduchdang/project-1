#ifndef RANC_CORE_H
#define RANC_CORE_H

#include <stdint.h>

#include "core_sram.h"
#include "profiler.h"
#include "ranc_config.h"
#include "scheduler.h"

/* Mot o cua luoi RANC, nam o vi tri (x, y).
 * - Core binh thuong: CSRAM (1 dong / neuron) + scheduler + loai axon.
 * - O output bus (is_output_bus = 1): khong chay nhu core; neuron gui toi
 *   o nay thi spike ra cong dst_axon (< num_outputs) cua output bus. */
typedef struct {
    uint32_t id;  /* = x + y * nx */
    uint32_t x;
    uint32_t y;
    core_sram sram;
    scheduler sched;
    uint32_t num_axons;        /* A */
    uint8_t *axon_type;        /* [A]: loai cua axon i, 0..W-1 (mang "axons") */
    uint32_t num_neurons_used; /* so neuron model nap vao (dong 0..used-1) */
    int is_output_bus;
    uint32_t num_outputs;      /* chi dung khi is_output_bus */
} ranc_core;

/* Khoi tao va dua ve trang thai rong (xem core_reset). */
int  core_init(ranc_core *c, const ranc_config *cfg, profiler_t *prof,
               uint32_t x, uint32_t y);
void core_free(ranc_core *c);

/* Core rong: moi dong CSRAM = dong mac dinh (th_pos = 1, khong connection),
 * axon_type = 0, khong neuron nao dung, khong phai output bus.
 * Ghi qua core_sram_row_mut nen KHONG dem. */
int core_reset(ranc_core *c, const ranc_config *cfg);

#endif
