
/* Vong lap mo phong (T21/T24), theo rancgrid.cpp cua RANC goc. */

#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include "sim.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#if defined(_WIN32)
#include <direct.h>
#define SIM_MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#include <sys/types.h>
#define SIM_MKDIR(p) mkdir((p), 0777)
#endif

#include "core_controller.h"
#include "noc.h"
#include "output_collector.h"
#include "ranc_status.h"

/* =========================================================
 * 1. DIRECTORY AND PATH UTILITIES
 * ========================================================= */

int sim_make_dir(const char *path)
{
    char buf[1024];
    size_t i, n;

    if (path == NULL || path[0] == '\0') {
        return RANC_ERR_ARG;
    }

    n = strlen(path);

    if (n >= sizeof(buf)) {
        return RANC_ERR_ARG;
    }

    memcpy(buf, path, n + 1);

    /* Tao tung cap (giong mkdir -p); bo qua cap dau. */
    for (i = 1; i <= n; i++) {
        if (buf[i] == '/' ||
            buf[i] == '\\' ||
            buf[i] == '\0') {

            char c = buf[i];

            buf[i] = '\0';

            if (buf[i - 1] != ':' &&
                SIM_MKDIR(buf) != 0 &&
                errno != EEXIST) {
                return RANC_ERR_IO;
            }

            buf[i] = c;
        }
    }

    return RANC_OK;
}

int sim_join_path(
    char *buf,
    size_t cap,
    const char *dir,
    const char *name)
{
    int n;

    if (buf == NULL ||
        dir == NULL ||
        name == NULL ||
        cap == 0) {
        return RANC_ERR_ARG;
    }

    n = snprintf(buf, cap, "%s/%s", dir, name);

    if (n < 0 || (size_t)n >= cap) {
        return RANC_ERR_ARG;
    }

    return RANC_OK;
}

/* =========================================================
 * 2. OUTPUT BUS
 * ========================================================= */

/* O output bus dau tien cua luoi (NULL neu khong co). */
static const ranc_core *find_output_bus(const ranc_grid *g)
{
    uint32_t i;
    uint32_t n = grid_num_cores(g);

    for (i = 0; i < n; i++) {
        if (g->cores[i].is_output_bus) {
            return &g->cores[i];
        }
    }

    return NULL;
}

/*
 * In dong output cua bo dem bus (dang 0/1 cho tung cong)
 * roi xoa bo dem.
 */
static int write_output_line(
    output_bus *bus,
    const ranc_core *ob,
    FILE *fp)
{
    uint32_t n = ob == NULL ? 0u : ob->num_outputs;
    uint8_t *mark = NULL;
    size_t i;

    if (fp != NULL && n > 0) {
        mark = (uint8_t *)calloc(n, 1);

        if (mark == NULL) {
            return RANC_ERR_CAPACITY;
        }

        for (i = 0; i < bus->len; i++) {
            if (bus->ids[i] < n) {
                mark[bus->ids[i]] = 1;
            }
        }

        for (i = 0; i < n; i++) {
            fputs(mark[i] ? "1 " : "0 ", fp);
        }

        free(mark);
    }

    if (fp != NULL) {
        fputc('\n', fp);

        if (ferror(fp)) {
            return RANC_ERR_IO;
        }
    }

    return output_bus_flush(bus, 0, NULL);
}

/* =========================================================
 * 3. INPUT PACKET INJECTION
 * ========================================================= */

/* Bom packet dau vao cua tick k qua router cua core (0,0). */
static int inject(
    ranc_grid *g,
    const ranc_config *cfg,
    const ranc_model *model,
    uint64_t k,
    output_bus *bus)
{
    const ranc_packet_list *list;
    uint32_t i;

    if (model == NULL ||
        model->ticks == NULL ||
        k >= model->num_ticks) {
        return RANC_OK;
    }

    list = &model->ticks[k];

    for (i = 0; i < list->len; i++) {
        ranc_packet p;
        int rc;

        p.dx = (int32_t)list->items[i].x;
        p.dy = (int32_t)list->items[i].y;
        p.axon = list->items[i].axon;
        p.delay = list->items[i].tick;

        rc = noc_send(g, cfg, 0, &p, bus);

        if (rc < 0) {
            return rc;
        }
    }

    return RANC_OK;
}

/* =========================================================
 * 4. SCHEDULER IDLE CHECK
 * ========================================================= */

/* 1 neu word hien tai cua scheduler khong co spike nao. */
static int sched_idle(const scheduler *s)
{
    const uint64_t *w =
        s->slots + (size_t)s->curr * s->slot_words;

    uint32_t i;

    for (i = 0; i < s->slot_words; i++) {
        if (w[i] != 0) {
            return 0;
        }
    }

    return 1;
}

/* =========================================================
 * 5. INTERNAL SIMULATION LOOP
 * ========================================================= */

/*
 * Ham noi bo thuc hien simulation.
 *
 * collector == NULL:
 *     Khong thu thap output vao OutputCollector.
 *
 * trace == NULL:
 *     Khong ghi trace.
 *
 * collector va trace deu khong NULL:
 *     Vua thu thap output vua ghi trace.
 */
static int sim_run_core(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    FILE *out_fp,
    output_collector *collector,
    const ranc_core_trace *trace,
    sim_tick_hook hook,
    void *ctx);

static int sim_run_fp_internal(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    FILE *out_fp,
    output_collector *collector,
    const ranc_core_trace *trace)
{
    return sim_run_core(g, cfg, prof, model, ticks, out_fp,
                        collector, trace, NULL, NULL);
}

int sim_run_hook(ranc_grid *g, const ranc_config *cfg, profiler_t *prof,
                 const ranc_model *model, uint64_t ticks, FILE *out_fp,
                 sim_tick_hook hook, void *ctx)
{
    return sim_run_core(g, cfg, prof, model, ticks, out_fp,
                        NULL, NULL, hook, ctx);
}

/*
 * Vong lap chung. collector, trace, hook deu co the NULL.
 * hook duoc goi moi tick, ngay truoc khi output bus in dong cua tick truoc.
 */
static int sim_run_core(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    FILE *out_fp,
    output_collector *collector,
    const ranc_core_trace *trace,
    sim_tick_hook hook,
    void *ctx)
{
    const ranc_core *ob;

    output_bus bus;

    uint32_t i, n;
    uint64_t t;

    int rc;

    if (g == NULL ||
        cfg == NULL ||
        g->cores == NULL) {
        return RANC_ERR_ARG;
    }

    n = grid_num_cores(g);
    ob = find_output_bus(g);

    output_bus_init(&bus);

    /*
     * Kiem tra OutputCollector neu duoc yeu cau.
     */
    if (collector != NULL) {
        if (ob == NULL ||
            collector->spike_counts == NULL ||
            collector->seen == NULL ||
            collector->num_outputs == 0 ||
            collector->num_outputs != ob->num_outputs) {

            output_bus_free(&bus);

            return RANC_ERR_ARG;
        }
    }

    /* -----------------------------------------------------
     * Tick 0: bom packet dau vao.
     * ----------------------------------------------------- */

    prof_set_tick(prof, 0);

    rc = inject(g, cfg, model, 0, &bus);

    /*
     * Thu thap output cua tick 0.
     */
    if (rc == RANC_OK && collector != NULL) {
        rc = output_collector_collect_tick(
            collector,
            &bus,
            0
        );
    }

    /* -----------------------------------------------------
     * Main simulation loop: tick 1 -> ticks.
     * ----------------------------------------------------- */

    for (t = 1; rc == RANC_OK && t <= ticks; t++) {

        prof_set_tick(prof, t);

        /* 1. Advance scheduler cua cac core. */
        for (i = 0; i < n; i++) {
            if (!g->cores[i].is_output_bus) {
                sched_advance(&g->cores[i].sched);
            }
        }

        /* 2. Goi hook (neu co), roi ghi output cua tick truoc va xoa OutputBus. */
        if (hook != NULL && t > 1) {
            rc = hook(ctx, &bus, t - 1);
        }
        if (rc == RANC_OK) {
            rc = write_output_line(&bus, ob, out_fp);
        }

        /* 3. Bom packet dau vao cua tick hien tai. */
        if (rc == RANC_OK) {
            rc = inject(g, cfg, model, t, &bus);
        }

        /* 4. Chay Core Controller cho tung core. */
        for (i = 0; rc == RANC_OK && i < n; i++) {

            ranc_core *c = &g->cores[i];

            if (c->is_output_bus) {
                continue;
            }

            if (cfg->skip_idle_cores &&
                sched_idle(&c->sched)) {
                continue;
            }

            rc = core_controller_tick_traced(
                g,
                c,
                cfg,
                t,
                &bus,
                trace
            );
        }

        /*
         * 5. Thu thap output sau khi tat ca core
         * da xu ly xong tick hien tai.
         */
        if (rc == RANC_OK && collector != NULL) {
            rc = output_collector_collect_tick(
                collector,
                &bus,
                t
            );
        }
    }



    /* Giai phong OutputBus. */
    output_bus_free(&bus);

    /* Kiem tra loi ghi file. */
    if (rc == RANC_OK &&
        out_fp != NULL &&
        fflush(out_fp) != 0) {
        rc = RANC_ERR_IO;
    }

    return rc;
}

/* =========================================================
 * 6. PUBLIC SIMULATION APIs
 * ========================================================= */

/*
 * API cu.
 * Khong thu thap output va khong ghi trace.
 */
int sim_run_fp(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    FILE *out_fp)
{
    return sim_run_fp_internal(
        g,
        cfg,
        prof,
        model,
        ticks,
        out_fp,
        NULL,
        NULL
    );
}

/*
 * Chay simulation va thu thap output spikes.
 */
int sim_run_fp_with_collector(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    FILE *out_fp,
    output_collector *collector)
{
    if (collector == NULL) {
        return RANC_ERR_ARG;
    }

    return sim_run_fp_internal(
        g,
        cfg,
        prof,
        model,
        ticks,
        out_fp,
        collector,
        NULL
    );
}

/*
 * Chay simulation voi ca OutputCollector va Trace.
 */
int sim_run_fp_with_collector_and_trace(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    FILE *out_fp,
    output_collector *collector,
    const ranc_core_trace *trace)
{
    if (collector == NULL || trace == NULL) {
        return RANC_ERR_ARG;
    }

    return sim_run_fp_internal(
        g,
        cfg,
        prof,
        model,
        ticks,
        out_fp,
        collector,
        trace
    );
}

/* =========================================================
 * 7. SIMULATION TO FILE
 * ========================================================= */

int sim_run(
    ranc_grid *g,
    const ranc_config *cfg,
    profiler_t *prof,
    const ranc_model *model,
    uint64_t ticks,
    const char *out_dir)
{
    return sim_run_dir_hook(g, cfg, prof, model, ticks, out_dir, NULL, NULL);
}

int sim_run_dir_hook(ranc_grid *g, const ranc_config *cfg, profiler_t *prof,
                     const ranc_model *model, uint64_t ticks,
                     const char *out_dir, sim_tick_hook hook, void *ctx)
{
    char path[1024];

    FILE *fp;

    int rc;

    if (out_dir == NULL) {
        return RANC_ERR_ARG;
    }

    rc = sim_make_dir(out_dir);

    if (rc == RANC_OK) {
        rc = sim_join_path(
            path,
            sizeof(path),
            out_dir,
            "output.txt"
        );
    }

    if (rc != RANC_OK) {
        return rc;
    }

    fp = fopen(path, "wb");

    if (fp == NULL) {
        return RANC_ERR_IO;
    }

    rc = sim_run_hook(g, cfg, prof, model, ticks, fp, hook, ctx);

    if (fclose(fp) != 0 && rc == RANC_OK) {
        rc = RANC_ERR_IO;
    }

    if (rc == RANC_OK && prof != NULL) {

        rc = sim_join_path(
            path,
            sizeof(path),
            out_dir,
            "summary.csv"
        );

        if (rc == RANC_OK) {
            rc = prof_write_summary(prof, path);
        }
    }

    return rc;
}
