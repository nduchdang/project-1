/* Tinh crossbar theo tile voi P compute unit (T34, thi nghiem E1/E2). */
#include "tile_engine.h"

#include <stdlib.h>
#include <string.h>

#include "bitvec.h"
#include "core_sram.h"
#include "neuron_block.h"
#include "profiler.h"
#include "ranc_status.h"

int tile_group_init(tile_group *g, uint32_t rows)
{
    if (g == NULL || rows == 0) {
        return RANC_ERR_ARG;
    }
    memset(g, 0, sizeof(*g));
    g->n = (tile_neuron *)malloc((size_t)rows * sizeof(*g->n));
    if (g->n == NULL) {
        return RANC_ERR_CAPACITY;
    }
    g->cap = rows;
    return RANC_OK;
}

void tile_group_free(tile_group *g)
{
    if (g != NULL) {
        free(g->n);
        memset(g, 0, sizeof(*g));
    }
}

static void mask_set_range(uint64_t *mask, uint32_t from, uint32_t to)
{
    uint32_t i;
    for (i = from; i < to; i++) {
        bitvec_set(mask, i, 1);
    }
}

/* 1 giao dich load: doc cac bit 'mask' cua moi dong trong nhom. */
static int load_tile(tile_group *g, ranc_core *c, const uint64_t *mask,
                     uint32_t first, uint32_t rows)
{
    uint32_t k, w;
    for (k = 0; k < rows; k++) {
        int rc = core_sram_read_masked(&c->sram, first + k, mask, g->n[k].bits);
        if (rc != RANC_OK) {
            return rc;
        }
    }
    for (w = 0; w < c->sram.row_words; w++) {
        g->loaded[w] |= mask[w];
    }
    return prof_call(c->sram.prof, c->id, PROF_CALL_LOAD, rows);
}

/* Dem 1 giao dich compute: moi neuron xet 'axons' axon. */
static int count_compute(const ranc_core *c, const ranc_config *cfg,
                         uint32_t rows, uint32_t axons)
{
    uint32_t batches = (rows - 1u) / cfg->num_compute_units + 1u;
    int rc = prof_cu_busy(c->sram.prof, c->id, (uint64_t)rows * axons);
    if (rc != RANC_OK) {
        return rc;
    }
    return prof_call(c->sram.prof, c->id, PROF_CALL_COMPUTE,
                     (uint64_t)batches * axons);
}

/* Giai ma tham so sau lan doc dau tien cua nhom. */
static int start_group(tile_group *g, const ranc_config *cfg, uint32_t rows)
{
    uint32_t k;
    for (k = 0; k < rows; k++) {
        tile_neuron *n = &g->n[k];
        int rc = csram_row_decode(cfg, n->bits, &n->row);
        if (rc != RANC_OK) {
            return rc;
        }
        n->acc = n->row.v;
        n->active = 0;
    }
    return RANC_OK;
}

int tile_group_compute(tile_group *g, ranc_core *c, const ranc_config *cfg,
                       const uint64_t *spikes, uint32_t first, uint32_t rows)
{
    const uint32_t A = cfg->num_axons;
    const uint32_t Ta = ranc_config_tile_axons(cfg);
    profiler_t *prof = c->sram.prof;
    uint64_t mask[BITVEC_WORDS(RANC_MAX_ROW_BITS)];
    int started = 0;
    uint32_t a, k;
    int rc;

    if (rows == 0 || rows > g->cap) {
        return RANC_ERR_RANGE;
    }
    memset(g->loaded, 0, sizeof(g->loaded));
    for (k = 0; k < rows; k++) {
        memset(g->n[k].bits, 0, sizeof(g->n[k].bits));
    }

    for (a = 0; a < A; a += Ta) {
        uint32_t end = A - a < Ta ? A : a + Ta;
        uint32_t axons = end - a;

        if (cfg->axon_scan == RANC_AXON_SCAN_ACTIVE) {
            axons = bitvec_popcount_range(spikes, a, end);
            if (axons == 0) {
                continue; /* khong co spike: tile khong gop gi vao tong */
            }
        }

        memset(mask, 0, sizeof(mask));
        mask_set_range(mask, a, end);
        if (!started) {
            mask_set_range(mask, A, c->sram.row_bits);
        }
        rc = load_tile(g, c, mask, first, rows);
        if (rc == RANC_OK && !started) {
            rc = start_group(g, cfg, rows);
            started = 1;
        }
        for (k = 0; rc == RANC_OK && k < rows; k++) {
            tile_neuron *n = &g->n[k];
            /* conn nam o dau dong nen n->bits dung truc tiep lam conn. */
            rc = neuron_block_accumulate(cfg, &n->row, n->bits, spikes,
                                         c->axon_type, a, end, &n->acc,
                                         &n->active);
            if (rc == RANC_OK) {
                rc = prof_ops(prof, c->id, PROF_OP_AND, 1, axons);
            }
        }
        if (rc == RANC_OK) {
            rc = count_compute(c, cfg, rows, axons);
        }
        if (rc != RANC_OK) {
            return rc;
        }
    }

    if (!started) { /* moi tile bi bo qua: van can tham so de xet leak */
        memset(mask, 0, sizeof(mask));
        mask_set_range(mask, A, c->sram.row_bits);
        rc = load_tile(g, c, mask, first, rows);
        if (rc == RANC_OK) {
            rc = start_group(g, cfg, rows);
        }
        if (rc == RANC_OK) {
            rc = count_compute(c, cfg, rows, 1);
        }
        if (rc != RANC_OK) {
            return rc;
        }
    }

    for (k = 0; k < rows; k++) {
        tile_neuron *n = &g->n[k];
        for (a = 0; a < A; a++) {
            bitvec_set(n->row.conn, a, bitvec_get(n->bits, a));
        }
        rc = neuron_block_fire(cfg, &n->row, n->acc, &n->fired);
        if (rc == RANC_OK) {
            /* +1: phep cong leak */
            rc = prof_ops(prof, c->id, PROF_OP_ADD, n->active + 1u, cfg->bits);
        }
        if (rc != RANC_OK) {
            return rc;
        }
    }
    return RANC_OK;
}

int tile_group_store(tile_group *g, ranc_core *c, const ranc_config *cfg,
                     uint32_t first, uint32_t rows)
{
    /* Truong v nam ngay sau A bit conn, bu 2 trong cfg->bits bit. */
    const uint32_t vmask = cfg->bits >= 32u ? 0xFFFFFFFFu
                                            : ((1u << cfg->bits) - 1u);
    uint32_t k;
    int rc;

    if (rows == 0 || rows > g->cap) {
        return RANC_ERR_RANGE;
    }
    for (k = 0; k < rows; k++) {
        tile_neuron *n = &g->n[k];
        uint32_t v = (uint32_t)n->row.v & vmask;
        if (cfg->writeback == RANC_WRITEBACK_POTENTIAL) {
            rc = core_sram_write_bits(&c->sram, first + k, cfg->num_axons,
                                      cfg->bits, v);
        } else {
            bitvec_put_bits(n->bits, cfg->num_axons, cfg->bits, v);
            rc = core_sram_write_masked(&c->sram, first + k, g->loaded,
                                        n->bits);
        }
        if (rc != RANC_OK) {
            return rc;
        }
    }
    return prof_call(c->sram.prof, c->id, PROF_CALL_STORE, rows);
}
