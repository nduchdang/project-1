#ifndef RANC_NEURON_BLOCK_H
#define RANC_NEURON_BLOCK_H

#include <stdint.h>

#include "core.h"
#include "ranc_config.h"

/* Tinh mot neuron (dong 'row' cua CSRAM) voi vector axon dau vao.
 * *fired = 1 neu neuron phat spike. Chua cai dat. */
int neuron_block_run(ranc_core *c, const ranc_config *cfg, uint32_t row,
                     const uint64_t *axon_spikes, int *fired);

#endif
