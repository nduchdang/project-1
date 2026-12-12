#ifndef RANC_CORE_CONTROLLER_H
#define RANC_CORE_CONTROLLER_H

#include <stdint.h>

#include "grid.h"
#include "output_bus.h"
#include "ranc_config.h"

/* Chay mot tick cho core c: doc scheduler, quet neuron, gui goi tin.
 * Chua cai dat. */
int core_controller_tick(ranc_grid *g, ranc_core *c, const ranc_config *cfg,
                         uint64_t tick, output_bus *out);

#endif
