#ifndef RANC_SIM_H
#define RANC_SIM_H

#include <stdint.h>

#include "grid.h"
#include "profiler.h"
#include "ranc_config.h"

/* Vong lap mo phong chinh: chay 'ticks' tick, ghi ket qua vao out_dir.
 * Chua cai dat. */
int sim_run(ranc_grid *g, const ranc_config *cfg, profiler_t *prof,
            uint64_t ticks, const char *out_dir);

#endif
