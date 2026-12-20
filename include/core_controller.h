#ifndef RANC_CORE_CONTROLLER_H
#define RANC_CORE_CONTROLLER_H

#include <stdint.h>

#include "grid.h"
#include "output_bus.h"
#include "ranc_config.h"

/* Chay mot tick cho core c (cai dat o src/core_controller.c):
 *   1) sched_read_current: lay spike cua A axon, 1 lan moi tick;
 *   2) voi moi dong can quet (row_scan = all: 0..N-1; used: 0..used-1):
 *      core_sram_read -> csram_row_decode -> neuron_block_run
 *      -> neu ban: noc_send packet {dx, dy, dst_axon, dst_tick}; NoC giao
 *         cho scheduler core dich hoac output bus (cong dst_axon) qua 'out'
 *      -> ghi lai: full_row = csram_row_encode + core_sram_write,
 *                  potential = chi truong v (core_sram_write_bits);
 *   3) sched_clear_current.
 * KHONG goi sched_advance (sim_run lam). O output bus: tra RANC_OK, khong lam gi.
 * Loi tra ngay ma loi (am); dong dang xu ly chua duoc ghi lai. */
int core_controller_tick(ranc_grid *g, ranc_core *c, const ranc_config *cfg,
                         uint64_t tick, output_bus *out);

#endif
