
/* Core controller: chay mot tick cho mot core (T19).
 *
 * Theo RANC goc (corecontroller.cpp), moi tick:
 *   1) Doc word hien tai cua scheduler -> bitvec spike cua A axon.
 *   2) Voi moi nhom tile_neurons dong can quet (tile_engine.h):
 *        tile_group_compute: load + compute lan luot tung tile
 *        -> neuron nao ban: tao packet va noc_send
 *        -> tile_group_store: ghi lai nhom.
 *      Mac dinh nhom = 1 dong, tile = ca A axon: giong RANC goc.
 *   3) Xoa word hien tai cua scheduler.
 *
 * Trace:
 *   - on_core_input: ghi nhan vector axon dau vao cua Core.
 *   - on_neuron_spike: ghi nhan neuron vua phat spike.
 *
 * Khi trace == NULL, controller hoat dong nhu phien ban cu.
 */

#include "core_controller.h"

#include <string.h>

#include "bitvec.h"
#include "csram_row.h"
#include "noc.h"
#include "ranc_status.h"
#include "tile_engine.h"

/* So dong can quet trong tick nay. */
static uint32_t rows_to_scan(
    const ranc_core *c,
    const ranc_config *cfg)
{
    uint32_t n = cfg->num_neurons;

    if (cfg->row_scan == RANC_ROW_SCAN_USED) {
        n = c->num_neurons_used;
    }

    /* SRAM nho hon N dong: chi quet so dong co that. */
    if (n > c->sram.num_rows) {
        n = c->sram.num_rows;
    }

    return n;
}

/* Gui spike cua neuron vua ban qua NoC. */
static int send_spike(
    ranc_grid *g,
    const ranc_config *cfg,
    const ranc_core *c,
    const csram_row_t *row,
    output_bus *out)
{
    ranc_packet pkt;

    pkt.dx = row->dx;
    pkt.dy = row->dy;
    pkt.axon = row->dst_axon;
    pkt.delay = row->dst_tick;

    return noc_send(g, cfg, c->id, &pkt, out);
}

/* Tinh mot nhom dong: load + compute, gui spike, roi store. */
static int run_group(
    ranc_grid *g,
    ranc_core *c,
    const ranc_config *cfg,
    uint64_t tick,
    output_bus *out,
    const ranc_core_trace *trace,
    tile_group *grp,
    const uint64_t *spikes,
    uint32_t first,
    uint32_t rows)
{
    uint32_t k;
    int rc = tile_group_compute(grp, c, cfg, spikes, first, rows);

    for (k = 0; rc >= 0 && k < rows; k++) {
        const csram_row_t *row = &grp->n[k].row;

        if (!grp->n[k].fired) {
            continue;
        }

        /* Ghi nhan neuron vua phat spike. */
        if (trace != NULL && trace->on_neuron_spike != NULL) {
            trace->on_neuron_spike(trace->user, tick, c->id, first + k, row);
        }

        /* Gui spike qua NoC. */
        rc = send_spike(g, cfg, c, row, out);
    }

    if (rc < 0) {
        return rc;
    }

    return tile_group_store(grp, c, cfg, first, rows);
}

/*
 * Core Controller co ho tro trace.
 */
int core_controller_tick_traced(
    ranc_grid *g,
    ranc_core *c,
    const ranc_config *cfg,
    uint64_t tick,
    output_bus *out,
    const ranc_core_trace *trace)
{
    uint64_t spikes[BITVEC_WORDS(RANC_MAX_AXONS)];
    tile_group grp;

    uint32_t n;
    uint32_t r;

    int rc;

    (void)tick; /* prof_set_tick do sim_run goi */

    if (g == NULL || c == NULL || cfg == NULL) {
        return RANC_ERR_ARG;
    }

    if (c->is_output_bus) {
        return RANC_OK;
    }

    if (c->sram.row_words > BITVEC_WORDS(RANC_MAX_ROW_BITS) ||
        c->sched.slot_words > BITVEC_WORDS(RANC_MAX_AXONS)) {
        return RANC_ERR_RANGE;
    }

    /* ==============================================
     * 1. Doc spike cua tick hien tai.
     * ============================================== */

    memset(spikes, 0, sizeof(spikes));

    rc = sched_read_current(&c->sched, spikes);

    if (rc < 0) {
        return rc;
    }

    /*
     * Trace vector axon dau vao.
     * Callback chi duoc goi khi scheduler read thanh cong.
     */
    if (trace != NULL && trace->on_core_input != NULL) {
        trace->on_core_input(
            trace->user,
            tick,
            c->id,
            spikes,
            cfg->num_axons
        );
    }

    /*
     * Khong bo qua core khong co spike:
     * leak van can duoc xu ly.
     */

    /* ==============================================
     * 2. Quet tung nhom dong SRAM (moi dong = mot neuron).
     * ============================================== */

    rc = prof_overhead(c->sram.prof, c->id, TILE_OVERHEAD_CYCLES);

    if (rc < 0) {
        return rc;
    }

    n = rows_to_scan(c, cfg);

    if (n > 0) {
        uint32_t step = cfg->tile_neurons < n ? cfg->tile_neurons : n;

        rc = tile_group_init(&grp, step);

        for (r = 0; rc >= 0 && r < n; r += step) {
            rc = run_group(
                g,
                c,
                cfg,
                tick,
                out,
                trace,
                &grp,
                spikes,
                r,
                n - r < step ? n - r : step
            );
        }

        tile_group_free(&grp);

        if (rc < 0) {
            return rc;
        }
    }

    /* ==============================================
     * 3. Xoa word scheduler vua xu ly.
     * ============================================== */

    rc = sched_clear_current(&c->sched);

    return rc < 0 ? rc : RANC_OK;
}

/*
 * API cu:
 * Khong bat trace de dam bao tuong thich voi code hien tai.
 */
int core_controller_tick(
    ranc_grid *g,
    ranc_core *c,
    const ranc_config *cfg,
    uint64_t tick,
    output_bus *out)
{
    return core_controller_tick_traced(
        g,
        c,
        cfg,
        tick,
        out,
        NULL
    );
}
