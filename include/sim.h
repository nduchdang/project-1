
#ifndef RANC_SIM_H
#define RANC_SIM_H

#include <stdint.h>
#include <stdio.h>

#include "core_controller.h"
#include "grid.h"
#include "model_json.h"
#include "output_bus.h"
#include "output_collector.h"
#include "profiler.h"
#include "ranc_config.h"

/*
 * Vong lap mo phong chinh.
 *
 * Tick 0:
 *   - Bom packet dau vao.
 *
 * Moi tick t = 1..ticks:
 *   1. prof_set_tick(t).
 *   2. Advance scheduler cua cac core.
 *   3. Ghi output cua tick truoc.
 *   4. Bom packet dau vao cua tick t.
 *   5. Chay Core Controller.
 *   6. Thu thap output neu co OutputCollector.
 *
 * out_fp == NULL: khong ghi output ra file.
 */
int sim_run_fp(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    FILE *out_fp
);

/*
 * Chay simulation va thu thap output spikes
 * qua OutputCollector sau moi tick.
 */
int sim_run_fp_with_collector(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    FILE *out_fp,
    output_collector *collector
);

/*
 * Chay simulation voi ca OutputCollector va Trace.
 *
 * collector:
 *     Thu thap spike dau ra cua OutputBus.
 *
 * trace:
 *     Ghi nhan vector axon dau vao cua tung Core
 *     va neuron phat spike.
 *
 * Ca hai doi tuong phai duoc khoi tao truoc khi goi.
 */
int sim_run_fp_with_collector_and_trace(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    FILE *out_fp,
    output_collector *collector,
    const ranc_core_trace *trace
);

/*
 * Chay simulation va ghi ket qua vao thu muc out_dir:
 *
 *   output.txt  : output spikes moi tick.
 *   summary.csv : tong cac su kien profiler.
 */
int sim_run(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    const char *out_dir
);

/* Tao thu muc, ke ca cac thu muc cha. */
int sim_make_dir(const char *path);

/* Ghep dir/name vao buf. */
int sim_join_path(
    char *buf,
    size_t cap,
    const char *dir,
    const char *name
);

#endif
