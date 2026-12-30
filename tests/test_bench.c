/* Test xuat benchmark (T28/T30): nhom load/store/compute/comm, dong CSV,
 * per_core.csv, va tong events.csv = summary (doi soat). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "grid.h"
#include "model_json.h"
#include "profiler.h"
#include "ranc_config.h"
#include "ranc_status.h"
#include "sim.h"
#include "test_util.h"

#define BENCH_CSV  "build/test_bench.csv"
#define EVENTS_CSV "build/test_bench_events.csv"
#define CORE_CSV   "build/test_bench_core.csv"

static void test_groups(void)
{
    profiler_t p;
    CHECK_EQ(prof_init(&p, 2), RANC_OK);
    CHECK_EQ(prof_event(&p, 0, PROF_SRAM_READ, 368), RANC_OK);
    CHECK_EQ(prof_event(&p, 1, PROF_SCHED_READ, 256), RANC_OK);
    CHECK_EQ(prof_event(&p, 0, PROF_SRAM_WRITE, 9), RANC_OK);
    CHECK_EQ(prof_event(&p, 0, PROF_SCHED_WRITE, 1), RANC_OK);
    CHECK_EQ(prof_event(&p, 0, PROF_SCHED_CLEAR, 256), RANC_OK);
    CHECK_EQ(prof_ops(&p, 0, PROF_OP_AND, 1, 256), RANC_OK);
    CHECK_EQ(prof_ops(&p, 0, PROF_OP_ADD, 3, 9), RANC_OK);
    CHECK_EQ(prof_event(&p, 0, PROF_PKT_HOP, 30), RANC_OK);
    CHECK_EQ(bench_group_count(&p, BENCH_LOAD), 2);
    CHECK_EQ(bench_group_bits(&p, BENCH_LOAD), 368 + 256);
    CHECK_EQ(bench_group_count(&p, BENCH_STORE), 3);
    CHECK_EQ(bench_group_bits(&p, BENCH_STORE), 9 + 1 + 256);
    CHECK_EQ(bench_group_count(&p, BENCH_COMPUTE), 4);
    CHECK_EQ(bench_group_bits(&p, BENCH_COMPUTE), 256 + 27);
    CHECK_EQ(bench_group_count(&p, BENCH_COMM), 1);
    CHECK(strcmp(bench_group_name(BENCH_COMPUTE), "compute") == 0);
    prof_free(&p);
}

/* So cot cua 1 dong CSV. */
static int columns(const char *line)
{
    int n = 1;
    for (; *line != '\0' && *line != '\n'; line++) {
        n += *line == ',';
    }
    return n;
}

static void test_append_rows(void)
{
    ranc_config cfg;
    profiler_t p;
    FILE *fp;
    char line[4096];
    int rows = 0, ncol = 0;

    remove(BENCH_CSV);
    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&p, 12), RANC_OK);
    CHECK_EQ(prof_event(&p, 3, PROF_SRAM_READ, 368), RANC_OK);
    CHECK_EQ(bench_append(BENCH_CSV, "a", &cfg, 5, &p), RANC_OK);
    CHECK_EQ(bench_append(BENCH_CSV, "b", &cfg, 5, &p), RANC_OK);
    CHECK_EQ(bench_append(BENCH_CSV, "co,phay", &cfg, 5, &p), RANC_ERR_ARG);
    CHECK_EQ(bench_append(NULL, "a", &cfg, 5, &p), RANC_ERR_ARG);

    fp = fopen(BENCH_CSV, "rb");
    CHECK(fp != NULL);
    while (fp != NULL && fgets(line, sizeof(line), fp) != NULL) {
        if (rows == 0) {
            ncol = columns(line);
            CHECK(strncmp(line, "label,num_neurons,", 18) == 0);
        } else {
            CHECK_EQ(columns(line), ncol); /* moi dong du cot */
        }
        if (rows == 1) {
            CHECK(strncmp(line, "a,256,256,4,3,4,16,9,11776,all,all,full_row,0,5,368,256,30,1,368,", 65) == 0);
        }
        rows++;
    }
    if (fp != NULL) {
        fclose(fp);
    }
    CHECK_EQ(rows, 3); /* tieu de + 2 dong */
    CHECK_EQ(ncol, 17 + 2 * PROF_NUM_EVENTS + 2 * BENCH_NUM_GROUPS +
                               3 + 2 * PROF_NUM_CALLS + 2);
    prof_free(&p);
    remove(BENCH_CSV);
}

/* Chay model that, ghi events.csv; tong count/bits theo su kien trong
 * events.csv phai bang tong cua profiler (summary.csv). Kiem tra per_core. */
static void test_events_reconcile(void)
{
    ranc_config cfg;
    profiler_t p;
    ranc_grid g;
    ranc_model m;
    FILE *fp;
    char line[256];
    uint64_t cnt[PROF_NUM_EVENTS] = {0}, bits[PROF_NUM_EVENTS] = {0};
    int ev, lines = 0;

    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&p, 12), RANC_OK);
    CHECK_EQ(prof_open_events(&p, EVENTS_CSV), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &p), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/rand_s3.json"), RANC_OK);
    CHECK_EQ(sim_run_fp(&g, &cfg, &p, &m, 6, NULL), RANC_OK);
    CHECK_EQ(prof_write_summary(&p, "build/test_bench_summary.csv"), RANC_OK);
    fflush(p.events_fp);

    fp = fopen(EVENTS_CSV, "r");
    CHECK(fp != NULL);
    while (fp != NULL && fgets(line, sizeof(line), fp) != NULL) {
        unsigned long long t, c, n, b;
        char name[32];
        if (lines++ == 0) {
            continue; /* tieu de */
        }
        if (sscanf(line, "%llu,%llu,%31[^,],%llu,%llu", &t, &c, name, &n, &b) == 5) {
            for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
                if (strcmp(name, prof_ev_name((prof_ev)ev)) == 0) {
                    cnt[ev] += n;
                    bits[ev] += b;
                }
            }
            CHECK(t <= 6);
        }
    }
    if (fp != NULL) {
        fclose(fp);
    }
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        CHECK_EQ(cnt[ev], prof_total_count(&p, (prof_ev)ev));
        CHECK_EQ(bits[ev], prof_total_bits(&p, (prof_ev)ev));
    }
    CHECK(lines > 1000);

    CHECK_EQ(bench_write_per_core(CORE_CSV, &p, 4), RANC_OK);
    fp = fopen(CORE_CSV, "rb");
    lines = 0;
    while (fp != NULL && fgets(line, sizeof(line), fp) != NULL) {
        if (lines == 1 + 6 * PROF_NUM_EVENTS) { /* core 6 = (2,1), SRAM_READ */
            CHECK(strncmp(line, "6,2,1,SRAM_READ,", 16) == 0);
        }
        lines++;
    }
    if (fp != NULL) {
        fclose(fp);
    }
    CHECK_EQ(lines, 1 + 12 * PROF_NUM_EVENTS);

    model_free(&m);
    grid_free(&g);
    prof_free(&p);
    remove(EVENTS_CSV);
    remove(CORE_CSV);
    remove("build/test_bench_summary.csv");
}

int main(void)
{
    printf("test_bench\n");
    RUN(test_groups);
    RUN(test_append_rows);
    RUN(test_events_reconcile);
    return TEST_RESULT();
}
