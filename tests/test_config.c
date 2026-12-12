#include "ranc_config.h"
#include "ranc_status.h"
#include "test_util.h"

#include <string.h>

static void test_default_row_bits(void)
{
    ranc_config cfg;
    ranc_config_default(&cfg);
    /* 256 + 9*(5+4) + 1 + 2*9 + log2(256) + log2(16)
     * = 256 + 81 + 1 + 18 + 8 + 4 = 368 bit = 46 byte */
    CHECK_EQ(csram_row_bits(&cfg), 368);
    CHECK_EQ(csram_row_bits(&cfg) % 8, 0);
    CHECK_EQ(csram_row_bits(&cfg) / 8, 46);
    CHECK_EQ(ranc_config_validate(&cfg), RANC_OK);
}

/* Cau hinh mac dinh phai giong simulator goc. */
static void test_default_matches_original(void)
{
    ranc_config cfg;
    ranc_config_default(&cfg);
    CHECK_EQ(cfg.num_neurons, 256);
    CHECK_EQ(cfg.num_axons, 256);
    CHECK_EQ(cfg.num_cores_x, 4);
    CHECK_EQ(cfg.num_cores_y, 3);
    CHECK_EQ(cfg.num_weights, 4);
    CHECK_EQ(cfg.max_tick_offset, 16);
    CHECK_EQ(cfg.neuron_reset_type, 1);
    CHECK_EQ(cfg.row_scan, RANC_ROW_SCAN_ALL);
    CHECK_EQ(cfg.axon_scan, RANC_AXON_SCAN_ALL);
    CHECK_EQ(cfg.writeback, RANC_WRITEBACK_FULL_ROW);
    CHECK_EQ(cfg.skip_idle_cores, 0);
}

/* configs/default.json phai trung khop ranc_config_default(). */
static void test_default_json_equals_default(void)
{
    ranc_config a, b;
    ranc_config_default(&a);
    memset(&b, 0x5A, sizeof(b)); /* rac: moi khoa phai co trong file */
    ranc_config_default(&b);
    b.bits = 1;
    b.num_cores_x = 99;
    CHECK_EQ(ranc_config_load_json(&b, "configs/default.json"), RANC_OK);
    CHECK(memcmp(&a, &b, sizeof(a)) == 0);
    CHECK_EQ(csram_row_bits(&b), 368);
}

static void test_load_partial_json(void)
{
    ranc_config cfg;
    ranc_config_default(&cfg);
    CHECK_EQ(ranc_config_load_json(&cfg, "fixtures/small_config.json"), RANC_OK);
    CHECK_EQ(cfg.num_axons, 64);
    CHECK_EQ(cfg.bits, 8);
    CHECK_EQ(cfg.num_cores_x, 3);
    CHECK_EQ(cfg.num_cores_y, 2);
    CHECK_EQ(cfg.axon_scan, RANC_AXON_SCAN_ACTIVE);
    CHECK_EQ(cfg.skip_idle_cores, 1);
    CHECK_EQ(cfg.num_weights, 4); /* giu mac dinh */
    /* 64 + 8*9 + 1 + 16 + 6 + 4 = 163 */
    CHECK_EQ(csram_row_bits(&cfg), 163);
}

/* Loi -> tra ma am va khong lam hong cfg. */
static void test_load_errors_keep_state(void)
{
    ranc_config cfg, before;
    ranc_config_default(&cfg);
    before = cfg;
    CHECK_EQ(ranc_config_load_json(&cfg, "fixtures/khong_co.json"), RANC_ERR_IO);
    CHECK_EQ(ranc_config_load_json(&cfg, "fixtures/bad_key.json"), RANC_ERR_ARG);
    CHECK_EQ(ranc_config_load_json(&cfg, "fixtures/bad_enum.json"), RANC_ERR_ARG);
    CHECK(memcmp(&cfg, &before, sizeof(cfg)) == 0); /* bits van = 9 */
    CHECK_EQ(cfg.bits, 9);
    CHECK_EQ(ranc_config_load_json(NULL, "configs/default.json"), RANC_ERR_ARG);
    CHECK_EQ(ranc_config_load_json(&cfg, NULL), RANC_ERR_ARG);
}

static void test_set_kv(void)
{
    ranc_config cfg, before;
    ranc_config_default(&cfg);
    CHECK_EQ(ranc_config_set_kv(&cfg, "bits=10"), RANC_OK);
    CHECK_EQ(cfg.bits, 10);
    CHECK_EQ(ranc_config_set_kv(&cfg, "sram_capacity_bytes=16384"), RANC_OK);
    CHECK_EQ(cfg.sram_capacity_bytes, 16384);
    CHECK_EQ(ranc_config_set_kv(&cfg, "row_scan=used"), RANC_OK);
    CHECK_EQ(cfg.row_scan, RANC_ROW_SCAN_USED);
    CHECK_EQ(ranc_config_set_kv(&cfg, "writeback=potential"), RANC_OK);
    CHECK_EQ(cfg.writeback, RANC_WRITEBACK_POTENTIAL);
    CHECK_EQ(ranc_config_set_kv(&cfg, "skip_idle_cores=true"), RANC_OK);
    CHECK_EQ(cfg.skip_idle_cores, 1);
    CHECK_EQ(ranc_config_set_kv(&cfg, "skip_idle_cores=0"), RANC_OK);
    CHECK_EQ(cfg.skip_idle_cores, 0);

    before = cfg;
    CHECK_EQ(ranc_config_set_kv(&cfg, "khong_co=1"), RANC_ERR_ARG);
    CHECK_EQ(ranc_config_set_kv(&cfg, "bits"), RANC_ERR_ARG);
    CHECK_EQ(ranc_config_set_kv(&cfg, "=5"), RANC_ERR_ARG);
    CHECK_EQ(ranc_config_set_kv(&cfg, "bits=abc"), RANC_ERR_ARG);
    CHECK_EQ(ranc_config_set_kv(&cfg, "bits=-1"), RANC_ERR_ARG);
    CHECK_EQ(ranc_config_set_kv(&cfg, "bits="), RANC_ERR_ARG);
    CHECK_EQ(ranc_config_set_kv(&cfg, "bits=99999999999"), RANC_ERR_RANGE);
    CHECK_EQ(ranc_config_set_kv(&cfg, "skip_idle_cores=2"), RANC_ERR_RANGE);
    CHECK_EQ(ranc_config_set_kv(&cfg, "row_scan=mot_nua"), RANC_ERR_ARG);
    CHECK_EQ(ranc_config_set_kv(&cfg, "bits=true"), RANC_ERR_ARG);
    CHECK(memcmp(&cfg, &before, sizeof(cfg)) == 0);
}

static void test_validate(void)
{
    ranc_config cfg;
    ranc_config_default(&cfg);
    cfg.bits = 0;
    CHECK_EQ(ranc_config_validate(&cfg), RANC_ERR_RANGE);
    ranc_config_default(&cfg);
    cfg.num_cores_x = 0;
    CHECK_EQ(ranc_config_validate(&cfg), RANC_ERR_RANGE);
    ranc_config_default(&cfg);
    cfg.max_tick_offset = 1;
    CHECK_EQ(ranc_config_validate(&cfg), RANC_ERR_RANGE);
    CHECK_EQ(ranc_config_validate(NULL), RANC_ERR_ARG);
}

/* SRAM khong du num_neurons dong: chi canh bao, validate van OK. */
static void test_sram_fits(void)
{
    ranc_config cfg;
    ranc_config_default(&cfg);
    CHECK_EQ(ranc_config_sram_rows(&cfg), 256);
    CHECK_EQ(ranc_config_sram_fits(&cfg), 1);          /* 256 <= 256 */

    cfg.sram_capacity_bytes = 4096;                     /* 89 dong */
    CHECK_EQ(ranc_config_sram_rows(&cfg), 89);
    CHECK_EQ(ranc_config_sram_fits(&cfg), 0);           /* 256 > 89 */
    CHECK_EQ(ranc_config_validate(&cfg), RANC_OK);      /* khong phai loi */

    cfg.num_neurons = 89;
    CHECK_EQ(ranc_config_sram_fits(&cfg), 1);
    cfg.num_neurons = 90;
    CHECK_EQ(ranc_config_sram_fits(&cfg), 0);

    ranc_config_default(&cfg);
    cfg.bits = 10;                                      /* 379 bit/dong -> 248 */
    CHECK_EQ(ranc_config_sram_rows(&cfg), 248);
    CHECK_EQ(ranc_config_sram_fits(&cfg), 0);
    CHECK_EQ(ranc_config_sram_fits(NULL), 0);
}

static void test_names(void)
{
    CHECK(strcmp(ranc_row_scan_name(RANC_ROW_SCAN_ALL), "all") == 0);
    CHECK(strcmp(ranc_axon_scan_name(RANC_AXON_SCAN_ACTIVE), "active") == 0);
    CHECK(strcmp(ranc_writeback_name(RANC_WRITEBACK_FULL_ROW), "full_row") == 0);
}

static void test_ceil_log2(void)
{
    CHECK_EQ(ranc_ceil_log2(0), 0);
    CHECK_EQ(ranc_ceil_log2(1), 0);
    CHECK_EQ(ranc_ceil_log2(2), 1);
    CHECK_EQ(ranc_ceil_log2(16), 4);
    CHECK_EQ(ranc_ceil_log2(17), 5);
    CHECK_EQ(ranc_ceil_log2(256), 8);
}

int main(void)
{
    printf("test_config\n");
    RUN(test_default_row_bits);
    RUN(test_default_matches_original);
    RUN(test_default_json_equals_default);
    RUN(test_load_partial_json);
    RUN(test_load_errors_keep_state);
    RUN(test_set_kv);
    RUN(test_validate);
    RUN(test_sram_fits);
    RUN(test_names);
    RUN(test_ceil_log2);
    return TEST_RESULT();
}
