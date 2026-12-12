#ifndef RANC_CORE_H
#define RANC_CORE_H

#include <stdint.h>

#include "core_sram.h"
#include "profiler.h"
#include "ranc_config.h"
#include "scheduler.h"

/* Mot core RANC: CSRAM + scheduler, nam o vi tri (x, y) tren luoi. */
typedef struct {
    uint32_t id;  /* = x + y * nx */
    uint32_t x;
    uint32_t y;
    core_sram sram;
    scheduler sched;
} ranc_core;

int  core_init(ranc_core *c, const ranc_config *cfg, profiler_t *prof,
               uint32_t x, uint32_t y);
void core_free(ranc_core *c);

#endif
