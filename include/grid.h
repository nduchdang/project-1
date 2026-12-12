#ifndef RANC_GRID_H
#define RANC_GRID_H

#include <stdint.h>

#include "core.h"
#include "profiler.h"
#include "ranc_config.h"

/* Luoi nx x ny core, core (x, y) nam o chi so x + y * nx. */
typedef struct {
    uint32_t nx;
    uint32_t ny;
    ranc_core *cores; /* [nx * ny] */
} ranc_grid;

int  grid_init(ranc_grid *g, const ranc_config *cfg, profiler_t *prof);
void grid_free(ranc_grid *g);

uint32_t grid_num_cores(const ranc_grid *g);

/* Chi so x + y * nx; tra RANC_ERR_RANGE (am) neu ngoai luoi. */
int64_t grid_index(const ranc_grid *g, uint32_t x, uint32_t y);

/* Con tro toi core (x, y), NULL neu ngoai luoi. */
ranc_core *grid_core(ranc_grid *g, uint32_t x, uint32_t y);

#endif
