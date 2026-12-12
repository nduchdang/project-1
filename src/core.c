#include "core.h"
#include "ranc_status.h"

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
    if (rc != RANC_OK) {
        core_free(c);
        return rc;
    }
    rc = sched_init(&c->sched, cfg, prof, c->id);
    if (rc != RANC_OK) {
        core_free(c);
        return rc;
    }
    return RANC_OK;
}

void core_free(ranc_core *c)
{
    if (c == NULL) {
        return;
    }
    core_sram_free(&c->sram);
    sched_free(&c->sched);
}
