/* Test hop dong neuron_block_run (xem include/neuron_block.h).
 * Khi ham con la stub (tra RANC_ERR_NOT_IMPLEMENTED) thi in SKIP va van qua;
 * khi A cai dat xong o T13, cac so lieu tinh tay ben duoi se duoc kiem tra. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "bitvec.h"
#include "csram_row.h"
#include "neuron_block.h"
#include "profiler.h"
#include "ranc_config.h"
#include "ranc_status.h"
#include "test_util.h"

static int implemented = 1;

static void skip(const char *name)
{
    implemented = 0;
    printf("  SKIP: neuron_block_run chua cai dat (%s)\n", name);
}

/* Cau hinh nho: A = 4 axon, W = 4 loai weight, bits = 9,
 * neuron_reset_type = 1 (doi xung). */
static void small_cfg(ranc_config *cfg)
{
    ranc_config_default(cfg);
    CHECK_EQ(ranc_config_set(cfg, "num_axons", "4"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "num_neurons", "2"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "num_weights", "4"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "bits", "9"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "neuron_reset_type", "1"), RANC_OK);
    CHECK_EQ(ranc_config_validate(cfg), RANC_OK);
}

/* Spike vao axon 0, 1, 3  -> axon_spikes = 0b1011.
 * Loai axon: axon0 = 0, axon1 = 1, axon2 = 0, axon3 = 2.
 * Weight (chung cho ca 2 neuron): w[0] = 3, w[1] = -1, w[2] = 2, w[3] = 0
 *   -> weight theo axon: axon0 = 3, axon1 = -1, axon2 = 3, axon3 = 2. */
static const uint8_t AXON_TYPE[4] = {0, 1, 0, 2};

static void set_weights(csram_row_t *r)
{
    r->weights[0] = 3;
    r->weights[1] = -1;
    r->weights[2] = 2;
    r->weights[3] = 0;
}

static void spikes_1011(uint64_t *s)
{
    s[0] = 0;
    bitvec_set(s, 0, 1);
    bitvec_set(s, 1, 1);
    bitvec_set(s, 3, 1);
}

/* Neuron 0: conn = axon 0, 1, 3 (0b1011); v = 0, leak = -1,
 *   th_pos = 3, th_neg = -5, v_reset = 0, reset_mode = 0 (tuyet doi).
 *   AND: 0b1011 & 0b1011 = 0b1011 -> axon tich cuc 0, 1, 3.
 *   Tich luy: 0 + 3 + (-1) + 2 = 4.   Leak: 4 - 1 = 3.
 *   3 >= th_pos (3) -> BAN.   Reset tuyet doi: v = v_reset = 0.
 *   Dem: OP_AND 1 phep x 4 bit; OP_ADD 3 + 1 = 4 phep x 9 bit = 36 bit.
 *
 * Neuron 1: conn = axon 1, 2 (0b0110); v = 2, leak = 0,
 *   th_pos = 5, th_neg = -5, v_reset = 0, reset_mode = 1 (tuyen tinh).
 *   AND: 0b0110 & 0b1011 = 0b0010 -> chi axon 1 (loai 1, w = -1).
 *   Tich luy: 2 - 1 = 1.   Leak: 1 + 0 = 1.
 *   1 < 5 -> KHONG ban; 1 > -5 -> khong reset am; v cuoi = 1.
 *   Dem: OP_AND 1 phep x 4 bit; OP_ADD 1 + 1 = 2 phep x 9 bit = 18 bit.
 *
 * Tong core 0: OP_AND count 2, bits 8; OP_ADD count 6, bits 54. */
static void test_4axon_2neuron(void)
{
    ranc_config cfg;
    profiler_t prof;
    csram_row_t n0, n1;
    uint64_t spikes[1];
    bool fired0 = false, fired1 = true;
    int rc;

    small_cfg(&cfg);
    CHECK_EQ(prof_init(&prof, 1), RANC_OK);
    spikes_1011(spikes);

    csram_row_default(&n0);
    bitvec_set(n0.conn, 0, 1);
    bitvec_set(n0.conn, 1, 1);
    bitvec_set(n0.conn, 3, 1);
    n0.v = 0;
    n0.leak = -1;
    n0.th_pos = 3;
    n0.th_neg = -5;
    n0.v_reset = 0;
    n0.reset_mode = 0;
    set_weights(&n0);

    csram_row_default(&n1);
    bitvec_set(n1.conn, 1, 1);
    bitvec_set(n1.conn, 2, 1);
    n1.v = 2;
    n1.leak = 0;
    n1.th_pos = 5;
    n1.th_neg = -5;
    n1.v_reset = 0;
    n1.reset_mode = 1;
    set_weights(&n1);

    rc = neuron_block_run(&cfg, &n0, spikes, AXON_TYPE, &prof, 0, &fired0);
    if (rc == RANC_ERR_NOT_IMPLEMENTED) {
        skip("4 axon x 2 neuron");
        /* Stub khong duoc dem gi. */
        CHECK_EQ(prof_total_count(&prof, PROF_OP_AND), 0);
        CHECK_EQ(prof_total_count(&prof, PROF_OP_ADD), 0);
        prof_free(&prof);
        return;
    }
    CHECK_EQ(rc, RANC_OK);
    CHECK_EQ(neuron_block_run(&cfg, &n1, spikes, AXON_TYPE, &prof, 0, &fired1),
             RANC_OK);

    CHECK(fired0 == true);
    CHECK_EQ(n0.v, 0);
    CHECK(fired1 == false);
    CHECK_EQ(n1.v, 1);

    CHECK_EQ(prof_count(&prof, 0, PROF_OP_AND), 2);
    CHECK_EQ(prof_bits(&prof, 0, PROF_OP_AND), 8);
    CHECK_EQ(prof_count(&prof, 0, PROF_OP_ADD), 6);
    CHECK_EQ(prof_bits(&prof, 0, PROF_OP_ADD), 54);

    /* Neuron block khong cham SRAM, scheduler, packet. */
    CHECK_EQ(prof_total_count(&prof, PROF_SRAM_READ), 0);
    CHECK_EQ(prof_total_count(&prof, PROF_SRAM_WRITE), 0);
    CHECK_EQ(prof_total_count(&prof, PROF_SCHED_READ), 0);
    CHECK_EQ(prof_total_count(&prof, PROF_PKT_SEND), 0);

    prof_free(&prof);
}

/* prof == NULL: van tinh dung, khong dem. */
static void test_prof_null(void)
{
    ranc_config cfg;
    csram_row_t n0;
    uint64_t spikes[1];
    bool fired = false;
    int rc;

    small_cfg(&cfg);
    spikes_1011(spikes);
    csram_row_default(&n0);
    bitvec_set(n0.conn, 0, 1);
    set_weights(&n0);
    n0.th_pos = 3;  /* v = 0 + 3 = 3 -> ban, reset ve 0 */

    rc = neuron_block_run(&cfg, &n0, spikes, AXON_TYPE, NULL, 0, &fired);
    if (rc == RANC_ERR_NOT_IMPLEMENTED) {
        skip("prof NULL");
        return;
    }
    CHECK_EQ(rc, RANC_OK);
    CHECK(fired == true);
    CHECK_EQ(n0.v, 0);
}

/* Tham so sai: RANC_ERR_ARG, row giu nguyen, khong dem. */
static void test_bad_args(void)
{
    ranc_config cfg;
    profiler_t prof;
    csram_row_t r;
    uint64_t spikes[1];
    bool fired = false;
    int rc;

    small_cfg(&cfg);
    CHECK_EQ(prof_init(&prof, 1), RANC_OK);
    spikes_1011(spikes);
    csram_row_default(&r);
    r.v = 7;

    rc = neuron_block_run(&cfg, &r, spikes, AXON_TYPE, &prof, 0, &fired);
    if (rc == RANC_ERR_NOT_IMPLEMENTED) {
        skip("tham so sai");
        prof_free(&prof);
        return;
    }
    /* Lan goi thu tren da tinh that: dat lai trang thai. */
    prof_free(&prof);
    CHECK_EQ(prof_init(&prof, 1), RANC_OK);
    r.v = 7;

    CHECK_EQ(neuron_block_run(NULL, &r, spikes, AXON_TYPE, &prof, 0, &fired),
             RANC_ERR_ARG);
    CHECK_EQ(neuron_block_run(&cfg, NULL, spikes, AXON_TYPE, &prof, 0, &fired),
             RANC_ERR_ARG);
    CHECK_EQ(neuron_block_run(&cfg, &r, NULL, AXON_TYPE, &prof, 0, &fired),
             RANC_ERR_ARG);
    CHECK_EQ(neuron_block_run(&cfg, &r, spikes, NULL, &prof, 0, &fired),
             RANC_ERR_ARG);
    CHECK_EQ(neuron_block_run(&cfg, &r, spikes, AXON_TYPE, &prof, 0, NULL),
             RANC_ERR_ARG);
    /* core_id ngoai profiler (prof co 1 core) */
    CHECK_EQ(neuron_block_run(&cfg, &r, spikes, AXON_TYPE, &prof, 1, &fired),
             RANC_ERR_ARG);

    CHECK_EQ(r.v, 7);
    CHECK_EQ(prof_total_count(&prof, PROF_OP_AND), 0);
    CHECK_EQ(prof_total_count(&prof, PROF_OP_ADD), 0);
    prof_free(&prof);
}

int main(void)
{
    printf("test_neuron_block\n");
    RUN(test_4axon_2neuron);
    RUN(test_prof_null);
    RUN(test_bad_args);
    if (!implemented)
        printf("  (mot so test bi SKIP vi neuron_block_run chua cai dat)\n");
    return TEST_RESULT();
}
