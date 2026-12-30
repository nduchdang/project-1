
#include "neuron_block.h"

#include "bitvec.h"
#include "ranc_status.h"

#include <stdint.h>

/*
 * Kiem tra cac tham so co ban cua neuron_block_run().
 *
 * Khong kiem tra toan bo ranc_config_validate() vi ham neuron block
 * chi can mot so truong cau hinh truc tiep lien quan den tinh toan.
 */
static int neuron_block_args_valid(const ranc_config *cfg,
                                   const csram_row_t *row,
                                   const uint64_t *axon_spikes,
                                   const uint8_t *axon_type,
                                   profiler_t *prof,
                                   uint32_t core_id,
                                   bool *fired)
{
    if (cfg == NULL ||
        row == NULL ||
        axon_spikes == NULL ||
        axon_type == NULL ||
        fired == NULL) {
        return RANC_ERR_ARG;
    }

    /* Gioi han kich thuoc du lieu. */
    if (cfg->num_axons == 0 ||
        cfg->num_axons > RANC_MAX_AXONS ||
        cfg->num_weights > RANC_MAX_WEIGHTS ||
        cfg->bits == 0 ||
        cfg->bits > 32) {
        return RANC_ERR_RANGE;
    }

    /* Chi ho tro hai cach xu ly nguong am. */
    if (cfg->neuron_reset_type > 1) {
        return RANC_ERR_RANGE;
    }

    /* reset_mode duoc luu bang 1 bit. */
    if (row->reset_mode > 1) {
        return RANC_ERR_RANGE;
    }

    /* Kiem tra profiler truoc khi bat dau dem. */
    if (prof != NULL) {
        if (core_id >= prof->num_cores) {
            return RANC_ERR_ARG;
        }

        if (prof->count == NULL || prof->bits == NULL) {
            return RANC_ERR_ARG;
        }
    }

    return RANC_OK;
}


/*
 * Buoc 1: cong weight cua cac axon tich cuc trong doan [from, to).
 *
 * Axon i tich cuc khi conn[i] va axon_spikes[i] deu bang 1. Xet tung word
 * 64 bit nen bo qua nhanh cac doan khong co axon tich cuc.
 */
int neuron_block_accumulate(const ranc_config *cfg,
                            const csram_row_t *row,
                            const uint64_t *conn,
                            const uint64_t *axon_spikes,
                            const uint8_t *axon_type,
                            uint32_t from, uint32_t to,
                            int64_t *v, uint64_t *active)
{
    uint32_t w;

    if (cfg == NULL || row == NULL || conn == NULL || axon_spikes == NULL ||
        axon_type == NULL || v == NULL || active == NULL) {
        return RANC_ERR_ARG;
    }
    if (from >= to || to > cfg->num_axons || to > RANC_MAX_AXONS) {
        return RANC_ERR_RANGE;
    }

    for (w = from / 64u; w <= (to - 1u) / 64u; w++) {
        uint64_t hits = conn[w] & axon_spikes[w];
        uint32_t base = w * 64u;
        uint32_t i;

        for (i = base; hits != 0; i++, hits >>= 1) {
            uint32_t type;

            if ((hits & 1u) == 0 || i < from) {
                continue;
            }
            if (i >= to) {
                break;
            }

            /* Axon dang hoat dong phai co loai weight hop le. */
            type = axon_type[i];
            if (type >= cfg->num_weights) {
                return RANC_ERR_RANGE;
            }

            *v += (int64_t)row->weights[type];
            (*active)++;
        }
    }

    return RANC_OK;
}


/*
 * Buoc 2: cong leak, so nguong, reset, roi ghi row->v.
 *
 * v la tong sau buoc 1. Loi -> row giu nguyen.
 */
int neuron_block_fire(const ranc_config *cfg,
                      csram_row_t *row,
                      int64_t v,
                      bool *fired)
{
    bool spike = false;

    if (cfg == NULL || row == NULL || fired == NULL) {
        return RANC_ERR_ARG;
    }
    if (cfg->neuron_reset_type > 1 || row->reset_mode > 1) {
        return RANC_ERR_RANGE;
    }

    /* Leak luon duoc cong, ke ca khi khong co axon nao phat spike. */
    v += (int64_t)row->leak;

    if (v >= (int64_t)row->th_pos) {

        spike = true;

        /* Tuyet doi: V = V_reset. Tuyen tinh: V = V - threshold_positive. */
        if (row->reset_mode == 0) {
            v = (int64_t)row->v_reset;
        } else {
            v -= (int64_t)row->th_pos;
        }

    } else {

        /* Bat doi xung: V < threshold_negative; doi xung: V <= ... */
        bool below = cfg->neuron_reset_type == 0
                         ? v < (int64_t)row->th_neg
                         : v <= (int64_t)row->th_neg;

        if (below) {
            /* Dung int64_t de -v_reset khong tran int32_t. */
            if (row->reset_mode == 0) {
                v = -(int64_t)row->v_reset;
            } else {
                v -= (int64_t)row->th_neg;
            }
        }
    }

    /* V cuoi cung phai vua cfg->bits bit co dau. */
    if (!csram_fits_signed(v, cfg->bits)) {
        return RANC_ERR_RANGE;
    }

    row->v = (int32_t)v;
    *fired = spike;

    return RANC_OK;
}


/*
 * Tinh tron ven mot neuron trong mot tick: buoc 1 tren ca A axon, buoc 2,
 * roi dem. Neu co loi: row khong thay doi, khong dem.
 */
int neuron_block_run(const ranc_config *cfg,
                     csram_row_t *row,
                     const uint64_t *axon_spikes,
                     const uint8_t *axon_type,
                     profiler_t *prof,
                     uint32_t core_id,
                     bool *fired)
{
    uint64_t active_count = 0;
    uint32_t and_bits;
    int64_t v;
    int rc;

    rc = neuron_block_args_valid(cfg, row, axon_spikes,
                                 axon_type, prof, core_id, fired);
    if (rc != RANC_OK) {
        return rc;
    }

    /* int64_t de tong trung gian khong tran. */
    v = (int64_t)row->v;

    rc = neuron_block_accumulate(cfg, row, row->conn, axon_spikes, axon_type,
                                 0, cfg->num_axons, &v, &active_count);
    if (rc == RANC_OK) {
        rc = neuron_block_fire(cfg, row, v, fired);
    }
    if (rc != RANC_OK) {
        return rc;
    }

    /* all: AND ca A bit; active: chi AND cac axon co spike. */
    and_bits = cfg->axon_scan == RANC_AXON_SCAN_ACTIVE
                   ? bitvec_popcount_range(axon_spikes, 0, cfg->num_axons)
                   : cfg->num_axons;
    if (and_bits > 0) {
        rc = prof_ops(prof, core_id, PROF_OP_AND, 1, and_bits);
        if (rc != RANC_OK) {
            return rc;
        }
    }

    /* Moi axon tich cuc mot phep cong weight, them mot phep cong leak. */
    return prof_ops(prof, core_id, PROF_OP_ADD, active_count + 1, cfg->bits);
}
