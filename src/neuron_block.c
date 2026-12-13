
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
 * Tinh toan mot neuron trong mot tick.
 *
 * Thu tu:
 * 1. Kiem tra tham so.
 * 2. AND connection voi axon spikes.
 * 3. Cong weight cua cac axon dang hoat dong.
 * 4. Cong leak.
 * 5. Kiem tra threshold duong.
 * 6. Xu ly reset.
 * 7. Kiem tra ket qua co vua cfg->bits bit co dau.
 * 8. Cap nhat row va profiler.
 *
 * Neu co loi:
 * - row khong thay doi.
 * - khong dem profiler.
 * - *fired khong duoc dam bao co gia tri.
 */
int neuron_block_run(const ranc_config *cfg,
                     csram_row_t *row,
                     const uint64_t *axon_spikes,
                     const uint8_t *axon_type,
                     profiler_t *prof,
                     uint32_t core_id,
                     bool *fired)
{
    uint32_t i;
    uint64_t active_count = 0;

    int64_t v;
    bool spike = false;

    int rc;

    /* ---------------------------------------------------------
     * 1. Kiem tra tham so
     * --------------------------------------------------------- */
    rc = neuron_block_args_valid(cfg, row, axon_spikes,
                                 axon_type, prof, core_id, fired);

    if (rc != RANC_OK) {
        return rc;
    }

    /*
     * Dung int64_t de tinh toan trung gian.
     * Tranh tran int32_t khi cong nhieu weight va leak.
     */
    v = (int64_t)row->v;


    /* ---------------------------------------------------------
     * 2. AND: connection AND axon_spikes
     * --------------------------------------------------------- */
    for (i = 0; i < cfg->num_axons; i++) {

        int connected = bitvec_get(row->conn, i);
        int has_spike = bitvec_get(axon_spikes, i);

        if (connected && has_spike) {

            uint32_t type = axon_type[i];

            /*
             * Axon dang hoat dong phai co loai weight hop le.
             */
            if (type >= cfg->num_weights) {
                return RANC_ERR_RANGE;
            }

            /*
             * Cong weight theo loai axon.
             */
            v += (int64_t)row->weights[type];

            active_count++;
        }
    }


    /* ---------------------------------------------------------
     * 3. Cong leak
     * --------------------------------------------------------- */

    /*
     * Leak luon duoc cong, ke ca khi khong co axon nao phat spike.
     */
    v += (int64_t)row->leak;


    /* ---------------------------------------------------------
     * 4. Kiem tra threshold duong
     * --------------------------------------------------------- */

    if (v >= (int64_t)row->th_pos) {

        spike = true;

        /*
         * Reset tuyet doi:
         * V = V_reset
         *
         * Reset tuyen tinh:
         * V = V - threshold_positive
         */
        if (row->reset_mode == 0) {
            v = (int64_t)row->v_reset;
        } else {
            v -= (int64_t)row->th_pos;
        }
    }


    /* ---------------------------------------------------------
     * 5. Kiem tra threshold am va reset
     * --------------------------------------------------------- */

    else {

        int negative_threshold_reached;

        if (cfg->neuron_reset_type == 0) {

            /*
             * Kieu bat doi xung:
             * V < threshold_negative
             */
            negative_threshold_reached =
                (v < (int64_t)row->th_neg);

        } else {

            /*
             * Kieu doi xung:
             * V <= threshold_negative
             */
            negative_threshold_reached =
                (v <= (int64_t)row->th_neg);
        }

        if (negative_threshold_reached) {

            /*
             * Reset tuyet doi:
             * V = -V_reset
             *
             * Dung int64_t de tranh loi khi -v_reset
             * vuot mien int32_t.
             */
            if (row->reset_mode == 0) {
                v = -(int64_t)row->v_reset;
            } else {

                /*
                 * Reset tuyen tinh:
                 * V = V - threshold_negative
                 */
                v -= (int64_t)row->th_neg;
            }
        }
    }


    /* ---------------------------------------------------------
     * 6. Kiem tra ket qua cuoi cung
     * --------------------------------------------------------- */

    /*
     * Gia tri V cuoi cung phai bieu dien duoc bang cfg->bits
     * bit co dau.
     *
     * Chua cap nhat row->v o buoc nay.
     */
    if (!csram_fits_signed(v, cfg->bits)) {
        return RANC_ERR_RANGE;
    }


    /* ---------------------------------------------------------
     * 7. Profiling
     * --------------------------------------------------------- */

    if (prof != NULL) {

        /*
         * Mot phep AND tren A bit.
         */
        rc = prof_ops(prof, core_id,
                      PROF_OP_AND,
                      1,
                      cfg->num_axons);

        if (rc != RANC_OK) {
            return rc;
        }

        /*
         * So phep ADD:
         * - Moi axon hoat dong: mot phep cong weight.
         * - Mot phep cong leak.
         */
        rc = prof_ops(prof, core_id,
                      PROF_OP_ADD,
                      active_count + 1,
                      cfg->bits);

        if (rc != RANC_OK) {
            return rc;
        }
    }


    /* ---------------------------------------------------------
     * 8. Cap nhat neuron
     * --------------------------------------------------------- */

    /*
     * Chi cap nhat sau khi tinh toan va kiem tra thanh cong.
     */
    row->v = (int32_t)v;

    /*
     * Ghi ket qua neuron co phat spike hay khong.
     */
    *fired = spike;

    return RANC_OK;
}
