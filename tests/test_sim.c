/* Test vong lap mo phong sim_run (T24).
 *  - golden: output giong het simulator RANC goc (fixtures/golden/<ten>.out.txt,
 *    sinh bang ban C++ goc github.com/UA-RCL/RANC voi simulator/config.json);
 *  - cong thuc dem: SRAM_READ = ticks * so core * so dong quet,
 *    bits(OP_AND) = ticks * so core * so dong * A (axon_scan = all);
 *  - doi chien luoc (row_scan, writeback) khong doi output. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core_sram.h"
#include "grid.h"
#include "model_json.h"
#include "profiler.h"
#include "ranc_config.h"
#include "ranc_status.h"
#include "sim.h"
#include "test_util.h"

#define OUT_TMP "build/test_sim_out.txt"

/* Doc ca file vao bo nho (NULL neu loi). */
static char *read_all(const char *path, long *len)
{
    FILE *fp = fopen(path, "rb");
    char *buf;
    long n;
    if (fp == NULL) {
        return NULL;
    }
    fseek(fp, 0, SEEK_END);
    n = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    buf = (char *)malloc((size_t)n + 1u);
    if (buf != NULL && fread(buf, 1, (size_t)n, fp) != (size_t)n) {
        free(buf);
        buf = NULL;
    }
    fclose(fp);
    if (buf != NULL) {
        buf[n] = '\0';
        *len = n;
    }
    return buf;
}

/* Nap model, chay 'ticks' tick, ghi output vao OUT_TMP. Tra RANC_*. */
static int run_model(const ranc_config *cfg, const char *model_path,
                     uint64_t ticks, profiler_t *prof)
{
    ranc_grid g;
    ranc_model m;
    FILE *fp;
    int rc;

    rc = grid_init(&g, cfg, prof);
    if (rc != RANC_OK) {
        return rc;
    }
    model_init(&m);
    rc = model_json_load(&m, &g, cfg, model_path);
    if (rc == RANC_OK) {
        fp = fopen(OUT_TMP, "wb");
        rc = fp == NULL ? RANC_ERR_IO : sim_run_fp(&g, cfg, prof, &m, ticks, fp);
        if (fp != NULL) {
            fclose(fp);
        }
    } else {
        fprintf(stderr, "  model_json_load %s: %s\n", model_path, m.error);
    }
    model_free(&m);
    grid_free(&g);
    return rc;
}

static int same_as(const char *golden)
{
    long la = 0, lb = 0;
    char *a = read_all(OUT_TMP, &la);
    char *b = read_all(golden, &lb);
    int same = a != NULL && b != NULL && la == lb && memcmp(a, b, (size_t)la) == 0;
    if (!same) {
        fprintf(stderr, "  khac golden: %s\n", golden);
    }
    free(a);
    free(b);
    return same;
}

static void check_golden(const char *name, uint64_t ticks)
{
    ranc_config cfg;
    char model[256], golden[256];
    snprintf(model, sizeof(model), "fixtures/%s.json", name);
    snprintf(golden, sizeof(golden), "fixtures/golden/%s.out.txt", name);
    ranc_config_default(&cfg);
    CHECK_EQ(run_model(&cfg, model, ticks, NULL), RANC_OK);
    CHECK(same_as(golden));
}

static void test_golden_two_core(void) { check_golden("two_core", 16); }
static void test_golden_rand_s1(void)  { check_golden("rand_s1", 30); }
static void test_golden_rand_s2(void)  { check_golden("rand_s2", 30); }
static void test_golden_rand_s3(void)  { check_golden("rand_s3", 30); }

/* Luoi 4 x 3 = 12 o, 1 o la output bus -> 11 core chay.
 * row_scan = all: moi core quet N = 256 dong moi tick. */
static void test_count_formula(void)
{
    ranc_config cfg;
    profiler_t prof;
    const uint64_t ticks = 7, cores = 11, rows = 256, A = 256;
    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&prof, 12), RANC_OK);
    CHECK_EQ(run_model(&cfg, "fixtures/rand_s1.json", ticks, &prof), RANC_OK);
    CHECK_EQ(prof_total_count(&prof, PROF_SRAM_READ), ticks * cores * rows);
    CHECK_EQ(prof_total_bits(&prof, PROF_SRAM_READ),
             ticks * cores * rows * csram_row_bits(&cfg));
    CHECK_EQ(prof_total_count(&prof, PROF_SRAM_WRITE), ticks * cores * rows);
    CHECK_EQ(prof_total_count(&prof, PROF_OP_AND), ticks * cores * rows);
    CHECK_EQ(prof_total_bits(&prof, PROF_OP_AND), ticks * cores * rows * A);
    CHECK_EQ(prof_total_count(&prof, PROF_SCHED_READ), ticks * cores);
    CHECK_EQ(prof_total_count(&prof, PROF_SCHED_CLEAR), ticks * cores);
    /* moi packet gui di deu den noi: SEND = DELIVER */
    CHECK_EQ(prof_total_count(&prof, PROF_PKT_SEND),
             prof_total_count(&prof, PROF_PKT_DELIVER));
    /* OP_ADD >= 1 leak moi neuron moi tick */
    CHECK(prof_total_count(&prof, PROF_OP_ADD) >= ticks * cores * rows);
    prof_free(&prof);
}

/* row_scan = used: chi 16 dong moi core co model (4 core), 7 core con lai
 * khong co dong nao -> SRAM_READ = ticks * 4 * 16. Output khong doi. */
static void test_strategies_same_output(void)
{
    static const char *keys[][2] = {
        {"row_scan", "used"},
        {"writeback", "potential"},
        {"axon_scan", "active"},
    };
    ranc_config cfg;
    profiler_t prof;
    size_t i;

    for (i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        ranc_config_default(&cfg);
        CHECK_EQ(ranc_config_set(&cfg, keys[i][0], keys[i][1]), RANC_OK);
        CHECK_EQ(prof_init(&prof, 12), RANC_OK);
        CHECK_EQ(run_model(&cfg, "fixtures/rand_s2.json", 30, &prof), RANC_OK);
        CHECK(same_as("fixtures/golden/rand_s2.out.txt"));
        if (i == 0) {
            CHECK_EQ(prof_total_count(&prof, PROF_SRAM_READ), 30u * 4u * 16u);
        }
        if (i == 1) {
            CHECK_EQ(prof_total_bits(&prof, PROF_SRAM_WRITE),
                     prof_total_count(&prof, PROF_SRAM_WRITE) * cfg.bits);
        }
        prof_free(&prof);
    }
}

/* skip_idle_cores: core khong co spike bi bo qua -> doc SRAM it hon.
 * (Output co the khac neu co neuron tu ban nho leak; chi kiem tra so dem.) */
static void test_skip_idle_reads_less(void)
{
    ranc_config cfg;
    profiler_t prof;
    uint64_t full, skip;

    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&prof, 12), RANC_OK);
    CHECK_EQ(run_model(&cfg, "fixtures/rand_s1.json", 10, &prof), RANC_OK);
    full = prof_total_count(&prof, PROF_SRAM_READ);
    prof_free(&prof);

    CHECK_EQ(ranc_config_set(&cfg, "skip_idle_cores", "1"), RANC_OK);
    CHECK_EQ(prof_init(&prof, 12), RANC_OK);
    CHECK_EQ(run_model(&cfg, "fixtures/rand_s1.json", 10, &prof), RANC_OK);
    skip = prof_total_count(&prof, PROF_SRAM_READ);
    prof_free(&prof);
    CHECK(skip < full);
    CHECK_EQ(skip % 256u, 0); /* moi core chay thi van quet du 256 dong */
}

/* Khong co model: luoi rong chay binh thuong, khong co dong output nao
 * co spike (khong co output bus -> dong rong). */
static void test_empty_grid(void)
{
    ranc_config cfg;
    profiler_t prof;
    ranc_grid g;
    FILE *fp;
    long len = 0;
    char *txt;

    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&prof, 12), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &prof), RANC_OK);
    fp = fopen(OUT_TMP, "wb");
    CHECK(fp != NULL);
    if (fp != NULL) {
        CHECK_EQ(sim_run_fp(&g, &cfg, &prof, NULL, 3, fp), RANC_OK);
        fclose(fp);
    }
    txt = read_all(OUT_TMP, &len);
    CHECK(txt != NULL && strcmp(txt, "\n\n\n") == 0);
    free(txt);
    CHECK_EQ(prof_total_count(&prof, PROF_SRAM_READ), 3u * 12u * 256u);
    CHECK_EQ(prof_total_count(&prof, PROF_PKT_SEND), 0);
    CHECK_EQ(sim_run_fp(NULL, &cfg, &prof, NULL, 3, NULL), RANC_ERR_ARG);
    grid_free(&g);
    prof_free(&prof);
}

/* sim_run ghi output.txt + summary.csv vao thu muc. */
static void test_sim_run_files(void)
{
    ranc_config cfg;
    profiler_t prof;
    ranc_grid g;
    ranc_model m;
    long len = 0;
    char *txt;

    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&prof, 12), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &prof), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/two_core.json"), RANC_OK);
    CHECK_EQ(sim_run(&g, &cfg, &prof, &m, 16, "build/test_sim_dir"), RANC_OK);
    txt = read_all("build/test_sim_dir/output.txt", &len);
    CHECK(txt != NULL);
    free(txt);
    txt = read_all("build/test_sim_dir/summary.csv", &len);
    CHECK(txt != NULL && strncmp(txt, "event,count,bits,bytes", 22) == 0);
    free(txt);
    CHECK_EQ(sim_run(&g, &cfg, &prof, &m, 1, NULL), RANC_ERR_ARG);
    /* thu muc long nhieu cap duoc tao tu dong */
    CHECK_EQ(sim_run(&g, &cfg, &prof, &m, 2, "build/test_sim_dir/a/b"), RANC_OK);
    txt = read_all("build/test_sim_dir/a/b/output.txt", &len);
    CHECK(txt != NULL);
    free(txt);
    model_free(&m);
    grid_free(&g);
    prof_free(&prof);
}

int main(void)
{
    printf("test_sim\n");
    RUN(test_golden_two_core);
    RUN(test_golden_rand_s1);
    RUN(test_golden_rand_s2);
    RUN(test_golden_rand_s3);
    RUN(test_count_formula);
    RUN(test_strategies_same_output);
    RUN(test_skip_idle_reads_less);
    RUN(test_empty_grid);
    RUN(test_sim_run_files);
    remove(OUT_TMP);
    return TEST_RESULT();
}
