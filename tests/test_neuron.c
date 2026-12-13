
/* Test cac truong hop bien cua neuron_block_run().
 * Cac test co ban nam trong test_neuron_block.c.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "bitvec.h"
#include "csram_row.h"
#include "neuron_block.h"
#include "ranc_config.h"
#include "ranc_status.h"
#include "test_util.h"

static int implemented = 1;

static void skip(const char *name)
{
    implemented = 0;
    printf("  SKIP: %s\n", name);
}

static void setup_cfg(ranc_config *cfg, uint32_t reset_type)
{
    ranc_config_default(cfg);

    CHECK_EQ(ranc_config_set(cfg, "num_axons", "4"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "num_neurons", "2"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "num_weights", "4"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "bits", "9"), RANC_OK);

    if (reset_type == 0)
        CHECK_EQ(ranc_config_set(cfg, "neuron_reset_type", "0"), RANC_OK);
    else
        CHECK_EQ(ranc_config_set(cfg, "neuron_reset_type", "1"), RANC_OK);

    CHECK_EQ(ranc_config_validate(cfg), RANC_OK);
}

static void setup_row(csram_row_t *row)
{
    csram_row_default(row);

    row->v = 0;
    row->v_reset = 0;
    row->leak = 0;
    row->th_pos = 100;
    row->th_neg = -100;
    row->reset_mode = 0;

    row->weights[0] = 3;
    row->weights[1] = -2;
    row->weights[2] = 5;
    row->weights[3] = 1;
}

static int run_neuron(
    const ranc_config *cfg,
    csram_row_t *row,
    const uint64_t *spikes,
    const uint8_t *axon_type,
    bool *fired)
{
    return neuron_block_run(
        cfg, row, spikes, axon_type, NULL, 0, fired
    );
}

/* 1. Co ket noi nhung khong co spike -> khong cong weight. */
static void test_connected_without_spike(void)
{
    ranc_config cfg;
    csram_row_t row;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {0, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 1);
    setup_row(&row);

    bitvec_set(row.conn, 0, 1);
    bitvec_set(row.conn, 1, 1);

    row.v = 10;
    row.leak = 2;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK_EQ(row.v, 12);
    CHECK(fired == false);
}

/* 2. Co spike nhung khong co ket noi -> khong cong weight. */
static void test_spike_without_connection(void)
{
    ranc_config cfg;
    csram_row_t row;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {0, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 1);
    setup_row(&row);

    bitvec_set(spikes, 0, 1);
    bitvec_set(spikes, 1, 1);

    row.v = 7;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK_EQ(row.v, 7);
    CHECK(fired == false);
}

/* 3. Chi cong weight cua axon vua co ket noi vua co spike. */
static void test_active_axon_weights(void)
{
    ranc_config cfg;
    csram_row_t row;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {0, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 1);
    setup_row(&row);

    bitvec_set(row.conn, 0, 1);
    bitvec_set(row.conn, 1, 1);
    bitvec_set(row.conn, 2, 1);

    bitvec_set(spikes, 0, 1);
    bitvec_set(spikes, 2, 1);

    /* Axon 0: +3; axon 2: +5. */
    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK_EQ(row.v, 8);
    CHECK(fired == false);
}

/* 4. Leak duong va am. */
static void test_leak(void)
{
    ranc_config cfg;
    csram_row_t row;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {0, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 1);
    setup_row(&row);

    row.v = 10;
    row.leak = 5;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK_EQ(row.v, 15);

    row.v = 10;
    row.leak = -7;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK_EQ(row.v, 3);
}

/* 5. Dung bang nguong duong van phat xung. */
static void test_positive_threshold_equal(void)
{
    ranc_config cfg;
    csram_row_t row;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {0, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 1);
    setup_row(&row);

    row.v = 10;
    row.leak = 2;
    row.th_pos = 12;
    row.v_reset = 0;
    row.reset_mode = 0;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK(fired == true);
    CHECK_EQ(row.v, 0);
}

/* 6. Reset duong tuyen tinh: v = v - th_pos. */
static void test_positive_linear_reset(void)
{
    ranc_config cfg;
    csram_row_t row;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {0, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 1);
    setup_row(&row);

    row.v = 10;
    row.leak = 5;
    row.th_pos = 12;
    row.reset_mode = 1;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK(fired == true);
    CHECK_EQ(row.v, 3);
}

/* 7. Negative threshold type 0: chi reset khi v < th_neg. */
static void test_negative_threshold_strict(void)
{
    ranc_config cfg;
    csram_row_t row;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {0, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 0);
    setup_row(&row);

    row.v = -5;
    row.th_neg = -5;
    row.reset_mode = 0;
    row.v_reset = 4;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK(fired == false);
    CHECK_EQ(row.v, -5);

    row.v = -6;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK_EQ(row.v, -4);
}

/* 8. Negative threshold type 1: reset khi v <= th_neg. */
static void test_negative_threshold_inclusive(void)
{
    ranc_config cfg;
    csram_row_t row;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {0, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 1);
    setup_row(&row);

    row.v = -5;
    row.th_neg = -5;
    row.reset_mode = 0;
    row.v_reset = 4;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK_EQ(row.v, -4);
}

/* 9. Negative reset tuyen tinh: v = v - th_neg. */
static void test_negative_linear_reset(void)
{
    ranc_config cfg;
    csram_row_t row;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {0, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 1);
    setup_row(&row);

    row.v = -8;
    row.th_neg = -5;
    row.reset_mode = 1;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_OK);
    CHECK_EQ(row.v, -3);
}

/* 10. Weight type khong hop le cua axon dang active -> RANGE.
 * Row phai duoc giu nguyen. */
static void test_invalid_active_axon_type(void)
{
    ranc_config cfg;
    csram_row_t row;
    csram_row_t before;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {4, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 1);
    setup_row(&row);

    bitvec_set(row.conn, 0, 1);
    bitvec_set(spikes, 0, 1);

    row.v = 10;
    before = row;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_ERR_RANGE);
    CHECK(memcmp(&row, &before, sizeof(row)) == 0);
}

/* 11. Dien the vuot mien signed 9-bit -> RANGE.
 * Signed 9-bit: -256 .. 255. */
static void test_voltage_out_of_range(void)
{
    ranc_config cfg;
    csram_row_t row;
    csram_row_t before;
    uint64_t spikes[1] = {0};
    uint8_t types[4] = {0, 1, 2, 3};
    bool fired = false;

    setup_cfg(&cfg, 1);
    setup_row(&row);

    row.v = 255;
    row.leak = 1;
    row.th_pos = 300;
    row.th_neg = -300;

    before = row;

    CHECK_EQ(run_neuron(&cfg, &row, spikes, types, &fired), RANC_ERR_RANGE);
    CHECK(memcmp(&row, &before, sizeof(row)) == 0);
}

int main(void)
{
    printf("test_neuron\n");

    RUN(test_connected_without_spike);
    RUN(test_spike_without_connection);
    RUN(test_active_axon_weights);
    RUN(test_leak);
    RUN(test_positive_threshold_equal);
    RUN(test_positive_linear_reset);
    RUN(test_negative_threshold_strict);
    RUN(test_negative_threshold_inclusive);
    RUN(test_negative_linear_reset);
    RUN(test_invalid_active_axon_type);
    RUN(test_voltage_out_of_range);

    if (!implemented)
        printf("  (mot so test bi SKIP)\n");

    return TEST_RESULT();
}
