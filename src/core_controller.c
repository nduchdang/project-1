/* Core controller: chay mot tick cho mot core (T19).
 *
 * Theo RANC goc (corecontroller.cpp), moi tick:
 *   1) doc word hien tai cua scheduler -> bitvec spike cua A axon (1 lan);
 *   2) voi moi dong can quet:
 *        core_sram_read -> csram_row_decode -> neuron_block_run
 *        -> neu ban: tao packet tu dx, dy, dst_axon, dst_tick va gui
 *           (toi output bus neu o dich la output bus, nguoc lai noc_send)
 *        -> ghi lai dong (ca dong hoac chi truong v, theo cfg->writeback);
 *   3) xoa word hien tai cua scheduler.
 * sched_advance KHONG goi o day: vong lap mo phong (sim_run) goi truoc moi tick.
 *
 * Phan cong dem: controller KHONG goi prof_ops cho AND/ADD (neuron_block_run
 * tu dem). SRAM_READ/WRITE, SCHED_READ/CLEAR do core_sram_* va sched_* dem;
 * PKT_* do noc_send dem. */
#include "core_controller.h"

#include <stdbool.h>
#include <string.h>

#include "bitvec.h"
#include "csram_row.h"
#include "neuron_block.h"
#include "noc.h"
#include "ranc_status.h"

/* So dong can quet trong tick nay. */
static uint32_t rows_to_scan(const ranc_core *c, const ranc_config *cfg)
{
    uint32_t n = cfg->num_neurons;
    if (cfg->row_scan == RANC_ROW_SCAN_USED) {
        n = c->num_neurons_used;
    }
    /* SRAM nho hon N dong (quet dung luong): chi quet so dong co that. */
    if (n > c->sram.num_rows) {
        n = c->sram.num_rows;
    }
    return n;
}

/* Gui spike cua neuron vua ban. O dich = (x + dx, y + dy). */
static int send_spike(ranc_grid *g, const ranc_core *c, const csram_row_t *row,
                      output_bus *out)
{
    int64_t tx = (int64_t)c->x + row->dx;
    int64_t ty = (int64_t)c->y + row->dy;
    ranc_core *dst;
    ranc_packet pkt;

    if (tx < 0 || ty < 0 || tx >= (int64_t)g->nx || ty >= (int64_t)g->ny) {
        return RANC_ERR_RANGE;
    }
    dst = grid_core(g, (uint32_t)tx, (uint32_t)ty);
    if (dst == NULL) {
        return RANC_ERR_RANGE;
    }
    if (dst->is_output_bus) {
        /* Spike ra cong dst_axon cua output bus. */
        if (out == NULL || row->dst_axon >= dst->num_outputs) {
            return out == NULL ? RANC_ERR_ARG : RANC_ERR_RANGE;
        }
        return output_bus_push(out, row->dst_axon);
    }
    pkt.dx = row->dx;
    pkt.dy = row->dy;
    pkt.axon = row->dst_axon;
    pkt.delay = row->dst_tick;
    return noc_send(g, c->id, &pkt);
}

/* Ghi lai dong 'r' sau khi tinh. buf dang chua dong da doc tu SRAM. */
static int write_back(ranc_core *c, const ranc_config *cfg, uint32_t r,
                      const csram_row_t *row, uint64_t *buf)
{
    int rc;
    if (cfg->writeback == RANC_WRITEBACK_POTENTIAL) {
        /* Chi truong v: nam ngay sau A bit connection, rong cfg->bits bit,
         * luu dang bu 2. */
        uint32_t mask = cfg->bits >= 32u ? 0xFFFFFFFFu
                                         : ((1u << cfg->bits) - 1u);
        return core_sram_write_bits(&c->sram, r, cfg->num_axons, cfg->bits,
                                    (uint32_t)row->v & mask);
    }
    rc = csram_row_encode(cfg, row, buf);
    if (rc != RANC_OK) {
        return rc;
    }
    return core_sram_write(&c->sram, r, buf);
}

int core_controller_tick(ranc_grid *g, ranc_core *c, const ranc_config *cfg,
                         uint64_t tick, output_bus *out)
{
    uint64_t spikes[BITVEC_WORDS(RANC_MAX_AXONS)];
    uint64_t buf[BITVEC_WORDS(RANC_MAX_ROW_BITS)];
    profiler_t *prof;
    uint32_t n, r;
    int rc;

    (void)tick; /* prof_set_tick do sim_run goi */
    if (g == NULL || c == NULL || cfg == NULL) {
        return RANC_ERR_ARG;
    }
    if (c->is_output_bus) {
        return RANC_OK; /* o output bus khong chay nhu core */
    }
    if (c->sram.row_words > BITVEC_WORDS(RANC_MAX_ROW_BITS) ||
        c->sched.slot_words > BITVEC_WORDS(RANC_MAX_AXONS)) {
        return RANC_ERR_RANGE;
    }
    prof = c->sram.prof;

    /* 1) Doc spike cua tick nay, mot lan cho ca core. */
    memset(spikes, 0, sizeof(spikes));
    rc = sched_read_current(&c->sched, spikes);
    if (rc < 0) {
        return rc;
    }

    /* skip_idle_cores: chua ap dung (giu nhu RANC goc, luon quet).
     * Bo qua core khong co spike se lam sai leak, nen de sim_run quyet. */

    /* 2) Quet tung dong (1 dong = 1 neuron). */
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
        rc = neuron_block_run(cfg, &row, spikes, c->axon_type, prof, c->id,
                              &fired);
        if (rc != RANC_OK) {
            return rc;
        }
        if (fired) {
            rc = send_spike(g, c, &row, out);
            if (rc < 0) {
                return rc;
            }
        }
        rc = write_back(c, cfg, r, &row, buf);
        if (rc < 0) {
            return rc;
        }
    }

    /* 3) Xoa word vua xu ly. */
    rc = sched_clear_current(&c->sched);
    return rc < 0 ? rc : RANC_OK;
}
