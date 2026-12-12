#include "core.h"
#include "csram_row.h"
#include "ranc_status.h"

#include <stdlib.h>
#include <string.h>

int core_init(ranc_core *c, const ranc_config *cfg, profiler_t *prof,
              uint32_t x, uint32_t y)
{
    int rc;
    if (c == NULL || cfg == NULL) {
        return RANC_ERR_ARG;
    }
    memset(c, 0, sizeof(*c));
    if (x >= cfg->num_cores_x || y >= cfg->num_cores_y) {
        return RANC_ERR_RANGE;
    }
    c->x = x;
    c->y = y;
    c->id = x + y * cfg->num_cores_x;
    rc = core_sram_init(&c->sram, cfg, prof, c->id);
    if (rc == RANC_OK) {
        rc = sched_init(&c->sched, cfg, prof, c->id);
    }
    if (rc == RANC_OK) {
        c->num_axons = cfg->num_axons;
        c->axon_type = (uint8_t *)calloc(cfg->num_axons, sizeof(uint8_t));
        rc = c->axon_type == NULL ? RANC_ERR_CAPACITY : RANC_OK;
    }
    if (rc == RANC_OK) {
        rc = core_reset(c, cfg);
    }
    if (rc != RANC_OK) {
        core_free(c);
    }
    return rc;
}

void core_free(ranc_core *c)
{
    if (c == NULL) {
        return;
    }
    core_sram_free(&c->sram);
    sched_free(&c->sched);
    free(c->axon_type);
    c->axon_type = NULL;
    c->num_axons = 0;
}

int core_reset(ranc_core *c, const ranc_config *cfg)
{
    uint64_t def[BITVEC_WORDS(RANC_MAX_ROW_BITS)];
    csram_row_t r;
    uint32_t row;
    int rc;
    if (c == NULL || cfg == NULL || c->axon_type == NULL) {
        return RANC_ERR_ARG;
    }
    if (csram_row_bits(cfg) != c->sram.row_bits) {
        return RANC_ERR_ARG; /* cfg khong khop voi core */
    }
    csram_row_default(&r);
    rc = csram_row_encode(cfg, &r, def);
    if (rc != RANC_OK) {
        return rc;
    }
    for (row = 0; row < c->sram.num_rows; row++) {
        memcpy(core_sram_row_mut(&c->sram, row), def,
               (size_t)c->sram.row_words * sizeof(uint64_t));
    }
    memset(c->axon_type, 0, c->num_axons);
    c->num_neurons_used = 0;
    c->is_output_bus = 0;
    c->num_outputs = 0;
    return RANC_OK;
}
