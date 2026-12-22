
/* Core controller: chay mot tick cho mot core (T19).
 *
 * Theo RANC goc (corecontroller.cpp), moi tick:
 *   1) Doc word hien tai cua scheduler -> bitvec spike cua A axon.
 *   2) Voi moi dong can quet:
 *        core_sram_read -> csram_row_decode -> neuron_block_run
 *        -> neu ban: tao packet va noc_send
 *        -> ghi lai dong SRAM.
 *   3) Xoa word hien tai cua scheduler.
 *
 * Trace:
 *   - on_core_input: ghi nhan vector axon dau vao cua Core.
 *   - on_neuron_spike: ghi nhan neuron vua phat spike.
 *
 * Khi trace == NULL, controller hoat dong nhu phien ban cu.
 */

#include "core_controller.h"

#include <stdbool.h>
#include <string.h>

#include "bitvec.h"
#include "csram_row.h"
#include "neuron_block.h"
#include "noc.h"
#include "ranc_status.h"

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

/* Ghi lai dong neuron sau khi tinh toan. */
static int write_back(
    ranc_core *c,
    const ranc_config *cfg,
    uint32_t r,
    const csram_row_t *row,
    uint64_t *buf)
{
    int rc;

    if (cfg->writeback == RANC_WRITEBACK_POTENTIAL) {
        uint32_t mask =
            cfg->bits >= 32u
                ? 0xFFFFFFFFu
                : ((1u << cfg->bits) - 1u);

        return core_sram_write_bits(
            &c->sram,
            r,
            cfg->num_axons,
            cfg->bits,
            (uint32_t)row->v & mask
        );
    }

    rc = csram_row_encode(cfg, row, buf);

    if (rc != RANC_OK) {
        return rc;
    }

    return core_sram_write(&c->sram, r, buf);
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
    uint64_t buf[BITVEC_WORDS(RANC_MAX_ROW_BITS)];

    profiler_t *prof;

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

    prof = c->sram.prof;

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
     * 2. Quet tung dong SRAM (moi dong = mot neuron).
     * ============================================== */

    n = rows_to_scan(c, cfg);

    for (r = 0; r < n; r++) {
        csram_row_t row;
        bool fired = false;

        rc = core_sram_read(&c->sram, r, buf);

        if (rc < 0) {
            return rc;
        }

        rc = csram_row_decode(cfg, buf, &row);

        if (rc != RANC_OK) {
            return rc;
        }

        rc = neuron_block_run(
            cfg,
            &row,
            spikes,
            c->axon_type,
            prof,
            c->id,
            &fired
        );

        if (rc != RANC_OK) {
            return rc;
        }

        if (fired) {
            /*
             * Ghi nhan neuron vua phat spike.
             */
            if (trace != NULL &&
                trace->on_neuron_spike != NULL) {
                trace->on_neuron_spike(
                    trace->user,
                    tick,
                    c->id,
                    r,
                    &row
                );
            }

            /*
             * Gui spike qua NoC.
             */
            rc = send_spike(
                g,
                cfg,
                c,
                &row,
                out
            );

            if (rc < 0) {
                return rc;
            }
        }

        /* Ghi lai dong SRAM sau khi neuron xu ly. */
        rc = write_back(
            c,
            cfg,
            r,
            &row,
            buf
        );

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
