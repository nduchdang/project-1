#include "csram_row.h"
#include "ranc_status.h"
#include "test_util.h"

#include <string.h>

static void test_fits(void)
{
    CHECK_EQ(csram_fits_signed(255, 9), 1);
    CHECK_EQ(csram_fits_signed(256, 9), 0);
    CHECK_EQ(csram_fits_signed(-256, 9), 1);
    CHECK_EQ(csram_fits_signed(-257, 9), 0);
    CHECK_EQ(csram_fits_unsigned(255, 8), 1);
    CHECK_EQ(csram_fits_unsigned(256, 8), 0);
    CHECK_EQ(csram_fits_unsigned(-1, 8), 0);
}

static void test_default_row(void)
{
    ranc_config cfg;
    csram_row_t r, back;
    uint64_t row[6];
    uint32_t i;
    ranc_config_default(&cfg);
    csram_row_default(&r);
    CHECK_EQ(r.th_pos, 1);
    CHECK_EQ(r.v, 0);
    CHECK_EQ(r.reset_mode, 0);
    memset(row, 0xFF, sizeof(row));
    CHECK_EQ(csram_row_encode(&cfg, &r, row), RANC_OK);
    CHECK_EQ(csram_row_decode(&cfg, row, &back), RANC_OK);
    CHECK_EQ(back.th_pos, 1);
    for (i = 0; i < cfg.num_axons; i++) {
        CHECK_EQ(bitvec_get(back.conn, i), 0);
    }
    /* th_pos nam o bit 256 + 3*9 = 283 */
    CHECK_EQ(bitvec_get_bits(row, 283, 9), 1);
}

/* Ma hoa roi giai ma lai phai ra dung tung truong, ke ca so am. */
static void test_roundtrip(void)
{
    ranc_config cfg;
    csram_row_t r, back;
    uint64_t row[6] = {0};
    ranc_config_default(&cfg);
    csram_row_default(&r);
    bitvec_set(r.conn, 0, 1);
    bitvec_set(r.conn, 3, 1);
    bitvec_set(r.conn, 255, 1);
    r.v = -5;
    r.v_reset = 7;
    r.leak = -1;
    r.th_pos = 255;
    r.th_neg = -256;
    r.weights[0] = 1;
    r.weights[1] = -1;
    r.weights[2] = 100;
    r.weights[3] = -100;
    r.reset_mode = 1;
    r.dx = -3;
    r.dy = 1;
    r.dst_axon = 250;
    r.dst_tick = 15;
    CHECK_EQ(csram_row_encode(&cfg, &r, row), RANC_OK);
    CHECK_EQ(csram_row_decode(&cfg, row, &back), RANC_OK);
    CHECK(memcmp(&r, &back, sizeof(r)) == 0);
    /* cac bit sau bit 367 phai bang 0 */
    CHECK_EQ(row[5] >> (368 - 320), 0);
}

/* Gia tri vuot do rong bit -> RANC_ERR_RANGE, dst giu nguyen. */
static void test_out_of_range(void)
{
    ranc_config cfg;
    csram_row_t r;
    uint64_t row[6], before[6];
    ranc_config_default(&cfg);
    memset(row, 0xAB, sizeof(row));
    memcpy(before, row, sizeof(row));

    csram_row_default(&r); r.v = 256;
    CHECK_EQ(csram_row_encode(&cfg, &r, row), RANC_ERR_RANGE);
    csram_row_default(&r); r.weights[3] = -257;
    CHECK_EQ(csram_row_encode(&cfg, &r, row), RANC_ERR_RANGE);
    csram_row_default(&r); r.reset_mode = 2;
    CHECK_EQ(csram_row_encode(&cfg, &r, row), RANC_ERR_RANGE);
    csram_row_default(&r); r.dst_axon = 256;
    CHECK_EQ(csram_row_encode(&cfg, &r, row), RANC_ERR_RANGE);
    csram_row_default(&r); r.dst_tick = 16;
    CHECK_EQ(csram_row_encode(&cfg, &r, row), RANC_ERR_RANGE);
    csram_row_default(&r); r.dx = 300;
    CHECK_EQ(csram_row_encode(&cfg, &r, row), RANC_ERR_RANGE);
    CHECK(memcmp(row, before, sizeof(row)) == 0);
    CHECK_EQ(csram_row_encode(&cfg, NULL, row), RANC_ERR_ARG);
    CHECK_EQ(csram_row_encode(&cfg, &r, NULL), RANC_ERR_ARG);
}

/* Cau hinh khac: bits = 8, A = 64, W = 2 -> dong 64+8*7+1+16+6+4 = 147 bit. */
static void test_other_config(void)
{
    ranc_config cfg;
    csram_row_t r, back;
    uint64_t row[3] = {0};
    ranc_config_default(&cfg);
    cfg.bits = 8;
    cfg.num_axons = 64;
    cfg.num_weights = 2;
    CHECK_EQ(csram_row_bits(&cfg), 147);
    csram_row_default(&r);
    r.v = -128;
    r.th_pos = 127;
    r.weights[1] = -7;
    r.dst_axon = 63;
    bitvec_set(r.conn, 63, 1);
    CHECK_EQ(csram_row_encode(&cfg, &r, row), RANC_OK);
    CHECK_EQ(csram_row_decode(&cfg, row, &back), RANC_OK);
    CHECK(memcmp(&r, &back, sizeof(r)) == 0);
    r.dst_axon = 64;
    CHECK_EQ(csram_row_encode(&cfg, &r, row), RANC_ERR_RANGE);
}

int main(void)
{
    printf("test_csram_row\n");
    RUN(test_fits);
    RUN(test_default_row);
    RUN(test_roundtrip);
    RUN(test_out_of_range);
    RUN(test_other_config);
    return TEST_RESULT();
}
