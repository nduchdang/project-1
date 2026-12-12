#include "grid.h"
#include "ranc_status.h"

#include <stdlib.h>
#include <string.h>

int grid_init(ranc_grid *g, const ranc_config *cfg, profiler_t *prof)
{
    uint32_t x, y, n;
    int rc;
    if (g == NULL || cfg == NULL) {
        return RANC_ERR_ARG;
    }
    memset(g, 0, sizeof(*g));
    if (cfg->num_cores_x == 0 || cfg->num_cores_y == 0) {
        return RANC_ERR_RANGE;
    }
    n = cfg->num_cores_x * cfg->num_cores_y;
    g->cores = (ranc_core *)calloc(n, sizeof(ranc_core));
    if (g->cores == NULL) {
        return RANC_ERR_CAPACITY;
    }
    g->nx = cfg->num_cores_x;
    g->ny = cfg->num_cores_y;
    for (y = 0; y < g->ny; y++) {
        for (x = 0; x < g->nx; x++) {
            rc = core_init(&g->cores[x + y * g->nx], cfg, prof, x, y);
            if (rc != RANC_OK) {
                grid_free(g);
                return rc;
            }
        }
    }
    return RANC_OK;
}

void grid_free(ranc_grid *g)
{
    uint32_t i, n;
    if (g == NULL) {
        return;
    }
    n = grid_num_cores(g);
    if (g->cores != NULL) {
        for (i = 0; i < n; i++) {
            core_free(&g->cores[i]);
        }
    }
    free(g->cores);
    memset(g, 0, sizeof(*g));
}

uint32_t grid_num_cores(const ranc_grid *g)
{
    return g == NULL ? 0u : g->nx * g->ny;
}

int64_t grid_index(const ranc_grid *g, uint32_t x, uint32_t y)
{
    if (g == NULL) {
        return RANC_ERR_ARG;
    }
    if (x >= g->nx || y >= g->ny) {
        return RANC_ERR_RANGE;
    }
    return (int64_t)x + (int64_t)y * (int64_t)g->nx;
}

ranc_core *grid_core(ranc_grid *g, uint32_t x, uint32_t y)
{
    int64_t idx = grid_index(g, x, y);
    if (idx < 0 || g->cores == NULL) {
        return NULL;
    }
    return &g->cores[idx];
}
