#include "bitvec.h"
#include "core_sram.h"
#include "ranc_status.h"
#include "test_util.h"

#include <string.h>

/* Mac dinh: 11776 byte = 256 dong x 46 byte, du cho 256 neuron. */
static void test_rows_default(void)
{
    ranc_config cfg;
    core_sram s;
    ranc_config_default(&cfg);
    CHECK_EQ(cfg.sram_capacity_bytes, 11776);
    CHECK_EQ(core_sram_max_rows(&cfg), 256);
    CHECK_EQ(core_sram_init(&s, &cfg, NULL, 0), RANC_OK);
    CHECK_EQ(s.num_rows, 256);
    core_sram_free(&s);
}

static void test_rows_4kb(void)
{
    ranc_config cfg;
    core_sram s;
    ranc_config_default(&cfg);
    cfg.sram_capacity_bytes = 4096;
    CHECK_EQ(core_sram_max_rows(&cfg), 89); /* floor(4096*8/368) */
    CHECK_EQ(core_sram_init(&s, &cfg, NULL, 0), RANC_OK);
    CHECK_EQ(s.num_rows, 89);
    CHECK_EQ(s.row_bits, 368);
    CHECK_EQ(s.row_words, 6);
    core_sram_free(&s);
}

static void test_too_small(void)
{
    ranc_config cfg;
    core_sram s;
    ranc_config_default(&cfg);
    cfg.sram_capacity_bytes = 40; /* 320 bit < 368 */
    CHECK_EQ(core_sram_init(&s, &cfg, NULL, 0), RANC_ERR_CAPACITY);
}

/* Quet dung luong: so dong = floor(cap*8/368). */
static void test_capacity_sweep(void)
{
    ranc_config cfg;
    ranc_config_default(&cfg);
    cfg.sram_capacity_bytes = 4 * 1024;
    CHECK_EQ(core_sram_max_rows(&cfg), 89);
    cfg.sram_capacity_bytes = 16 * 1024;
    CHECK_EQ(core_sram_max_rows(&cfg), 356);
    cfg.sram_capacity_bytes = 64 * 1024;
    CHECK_EQ(core_sram_max_rows(&cfg), 1424);
    cfg.sram_capacity_bytes = 46; /* dung 1 dong */
    CHECK_EQ(core_sram_max_rows(&cfg), 1);
}

/* Loi (ngoai mien, NULL) tra ma am, khong dem, khong doi du lieu. */
static void test_errors_not_counted(void)
{
    ranc_config cfg;
    profiler_t p;
    core_sram s;
    uint64_t buf[6] = {0};
    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&p, 1), RANC_OK);
    CHECK_EQ(core_sram_init(&s, &cfg, &p, 0), RANC_OK);
    CHECK_EQ(core_sram_read(&s, 1000, buf), RANC_ERR_RANGE);
    CHECK_EQ(core_sram_write(&s, 1000, buf), RANC_ERR_RANGE);
    CHECK_EQ(core_sram_read(&s, 0, NULL), RANC_ERR_ARG);
    CHECK_EQ(core_sram_write(&s, 0, NULL), RANC_ERR_ARG);
    CHECK_EQ(core_sram_read(NULL, 0, buf), RANC_ERR_ARG);
    CHECK_EQ(prof_total_count(&p, PROF_SRAM_READ), 0);
    CHECK_EQ(prof_total_count(&p, PROF_SRAM_WRITE), 0);
    core_sram_free(&s);
    prof_free(&p);
}

static void test_read_write_counted(void)
{
    ranc_config cfg;
    profiler_t p;
    core_sram s;
    uint64_t in[6], out[6];
    uint64_t *raw;

    ranc_config_default(&cfg);
    cfg.sram_capacity_bytes = 4096; /* 89 dong: dong 88 la dong cuoi */
    CHECK_EQ(prof_init(&p, 1), RANC_OK);
    CHECK_EQ(core_sram_init(&s, &cfg, &p, 0), RANC_OK);

    memset(in, 0, sizeof(in));
    bitvec_set(in, 0, 1);
    bitvec_set(in, 367, 1);
    CHECK_EQ(core_sram_write(&s, 88, in), RANC_OK);
    memset(out, 0, sizeof(out));
    CHECK_EQ(core_sram_read(&s, 88, out), RANC_OK);
    CHECK_EQ(bitvec_get(out, 0), 1);
    CHECK_EQ(bitvec_get(out, 367), 1);
    CHECK_EQ(bitvec_get(out, 1), 0);

    CHECK_EQ(core_sram_read(&s, 89, out), RANC_ERR_RANGE);
    CHECK_EQ(core_sram_write(&s, 89, in), RANC_ERR_RANGE);

    CHECK_EQ(prof_total_count(&p, PROF_SRAM_READ), 1);
    CHECK_EQ(prof_total_bits(&p, PROF_SRAM_READ), 368);
    CHECK_EQ(prof_total_count(&p, PROF_SRAM_WRITE), 1);
    CHECK_EQ(prof_total_bits(&p, PROF_SRAM_WRITE), 368);

    /* row_mut khong dem */
    raw = core_sram_row_mut(&s, 3);
    CHECK(raw != NULL);
    if (raw != NULL) {
        raw[0] = 0xABu;
    }
    CHECK(core_sram_row_mut(&s, 89) == NULL);
    CHECK_EQ(prof_total_count(&p, PROF_SRAM_READ), 1);
    CHECK_EQ(prof_total_count(&p, PROF_SRAM_WRITE), 1);
    CHECK_EQ(core_sram_read(&s, 3, out), RANC_OK);
    CHECK_EQ(out[0], 0xAB);

    core_sram_free(&s);
    prof_free(&p);
}

int main(void)
{
    printf("test_sram\n");
    RUN(test_rows_default);
    RUN(test_rows_4kb);
    RUN(test_too_small);
    RUN(test_capacity_sweep);
    RUN(test_errors_not_counted);
    RUN(test_read_write_counted);
    return TEST_RESULT();
}
