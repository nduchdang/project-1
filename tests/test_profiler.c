#include "profiler.h"
#include "ranc_status.h"
#include "test_util.h"

#include <stdlib.h>
#include <string.h>

#define EVENTS_CSV  "build/test_events.csv"
#define SUMMARY_CSV "build/test_summary.csv"

static int ev_index(const char *name)
{
    int i;
    for (i = 0; i < PROF_NUM_EVENTS; i++) {
        if (strcmp(prof_ev_name((prof_ev)i), name) == 0) {
            return i;
        }
    }
    return -1;
}

static void test_null_is_noop(void)
{
    CHECK_EQ(prof_init(NULL, 4), RANC_OK);
    CHECK_EQ(prof_event(NULL, 0, PROF_SRAM_READ, 368), RANC_OK);
    CHECK_EQ(prof_ops(NULL, 0, PROF_OP_ADD, 4, 9), RANC_OK);
    CHECK_EQ(prof_open_events(NULL, EVENTS_CSV), RANC_OK);
    CHECK_EQ(prof_write_summary(NULL, SUMMARY_CSV), RANC_OK);
    CHECK_EQ(prof_total_count(NULL, PROF_SRAM_READ), 0);
    CHECK_EQ(prof_count(NULL, 0, PROF_SRAM_READ), 0);
    prof_set_tick(NULL, 3);
    prof_free(NULL);
}

static void test_event_names(void)
{
    static const char *const want[PROF_NUM_EVENTS] = {
        "SRAM_READ", "SRAM_WRITE", "SCHED_READ", "SCHED_WRITE", "SCHED_CLEAR",
        "OP_AND", "OP_ADD", "PKT_SEND", "PKT_HOP", "PKT_DELIVER"
    };
    int i;
    CHECK_EQ(PROF_NUM_EVENTS, 10);
    for (i = 0; i < PROF_NUM_EVENTS; i++) {
        CHECK(strcmp(prof_ev_name((prof_ev)i), want[i]) == 0);
    }
}

static void test_bits_to_bytes(void)
{
    CHECK(bits_to_bytes(368) == 46.0);
    CHECK(bits_to_bytes(9) == 1.125);
    CHECK(bits_to_bytes(0) == 0.0);
}

static void test_counts_bits(void)
{
    profiler_t p;
    CHECK_EQ(prof_init(&p, 2), RANC_OK);
    CHECK_EQ(prof_event(&p, 0, PROF_SRAM_READ, 368), RANC_OK);
    CHECK_EQ(prof_event(&p, 1, PROF_SRAM_READ, 368), RANC_OK);
    CHECK_EQ(prof_ops(&p, 1, PROF_OP_ADD, 4, 9), RANC_OK);
    CHECK_EQ(prof_count(&p, 1, PROF_SRAM_READ), 1);
    CHECK_EQ(prof_bits(&p, 1, PROF_OP_ADD), 36);
    CHECK_EQ(prof_total_count(&p, PROF_SRAM_READ), 2);
    CHECK_EQ(prof_total_bits(&p, PROF_SRAM_READ), 736);
    CHECK_EQ(prof_total_count(&p, PROF_OP_ADD), 4);
    CHECK_EQ(prof_total_bits(&p, PROF_OP_ADD), 36);
    CHECK_EQ(prof_total_count(&p, PROF_PKT_HOP), 0);
    prof_free(&p);
}

/* Goi loi -> ma am, khong dem. */
static void test_errors_not_counted(void)
{
    profiler_t p;
    CHECK_EQ(prof_init(&p, 2), RANC_OK);
    CHECK_EQ(prof_event(&p, 2, PROF_SRAM_READ, 368), RANC_ERR_RANGE);
    CHECK_EQ(prof_event(&p, 0, PROF_NUM_EVENTS, 1), RANC_ERR_RANGE);
    CHECK_EQ(prof_ops(&p, 5, PROF_OP_AND, 10, 1), RANC_ERR_RANGE);
    CHECK_EQ(prof_total_count(&p, PROF_SRAM_READ), 0);
    CHECK_EQ(prof_total_count(&p, PROF_OP_AND), 0);
    prof_free(&p);
    CHECK_EQ(prof_init(&p, 0), RANC_ERR_ARG);
    prof_free(&p);
}

/* Tong cac dong trong events.csv phai bang summary.csv (count, bits, bytes). */
static void test_events_match_summary(void)
{
    profiler_t p;
    unsigned long long ev_count[PROF_NUM_EVENTS] = {0};
    unsigned long long ev_bits[PROF_NUM_EVENTS] = {0};
    double ev_bytes[PROF_NUM_EVENTS] = {0};
    char line[256], name[64];
    unsigned long long tick, count, bits;
    double bytes;
    unsigned core;
    int i, rows = 0;
    FILE *fp;

    CHECK_EQ(prof_init(&p, 4), RANC_OK);
    CHECK_EQ(prof_open_events(&p, EVENTS_CSV), RANC_OK);
    for (i = 0; i < 50; i++) {
        prof_set_tick(&p, (uint64_t)(i / 10));
        prof_event(&p, (uint32_t)(i % 4), (prof_ev)(i % PROF_NUM_EVENTS),
                   (uint64_t)(i * 7 + 1));
        prof_ops(&p, (uint32_t)(i % 3), PROF_OP_AND, (uint64_t)(i % 5), 256);
    }
    prof_event(&p, 9, PROF_SRAM_READ, 1); /* loi: khong ghi dong nao */
    CHECK_EQ(prof_write_summary(&p, SUMMARY_CSV), RANC_OK);

    fp = fopen(EVENTS_CSV, "r");
    CHECK(fp != NULL);
    if (fp != NULL) {
        CHECK(fgets(line, sizeof(line), fp) != NULL);
        CHECK(strcmp(line, "tick,core,event,count,bits,bytes\n") == 0);
        while (fgets(line, sizeof(line), fp) != NULL) {
            int idx;
            CHECK_EQ(sscanf(line, "%llu,%u,%63[^,],%llu,%llu,%lf",
                            &tick, &core, name, &count, &bits, &bytes), 6);
            idx = ev_index(name);
            CHECK(idx >= 0);
            if (idx >= 0) {
                ev_count[idx] += count;
                ev_bits[idx] += bits;
                ev_bytes[idx] += bytes;
            }
            rows++;
        }
        fclose(fp);
    }
    CHECK_EQ(rows, 100);

    fp = fopen(SUMMARY_CSV, "r");
    CHECK(fp != NULL);
    if (fp != NULL) {
        int seen = 0;
        CHECK(fgets(line, sizeof(line), fp) != NULL);
        CHECK(strcmp(line, "event,count,bits,bytes\n") == 0);
        while (fgets(line, sizeof(line), fp) != NULL) {
            int idx;
            CHECK_EQ(sscanf(line, "%63[^,],%llu,%llu,%lf",
                            name, &count, &bits, &bytes), 4);
            idx = ev_index(name);
            CHECK(idx >= 0);
            if (idx >= 0) {
                CHECK_EQ(count, ev_count[idx]);
                CHECK_EQ(bits, ev_bits[idx]);
                CHECK(bytes == ev_bytes[idx]); /* boi so cua 1/8: chinh xac */
                CHECK_EQ(count, prof_total_count(&p, (prof_ev)idx));
                CHECK_EQ(bits, prof_total_bits(&p, (prof_ev)idx));
            }
            seen++;
        }
        fclose(fp);
        CHECK_EQ(seen, PROF_NUM_EVENTS);
    }
    prof_free(&p);
    remove(EVENTS_CSV);
    remove(SUMMARY_CSV);
}

int main(void)
{
    printf("test_profiler\n");
    RUN(test_null_is_noop);
    RUN(test_event_names);
    RUN(test_bits_to_bytes);
    RUN(test_counts_bits);
    RUN(test_errors_not_counted);
    RUN(test_events_match_summary);
    return TEST_RESULT();
}
