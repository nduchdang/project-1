#include "bitvec.h"
#include "ranc_status.h"
#include "scheduler.h"
#include "test_util.h"

static void test_initial_state(void)
{
    ranc_config cfg;
    scheduler s;
    ranc_config_default(&cfg);
    CHECK_EQ(sched_init(&s, &cfg, NULL, 0), RANC_OK);
    CHECK_EQ(s.num_slots, 16);
    CHECK_EQ(s.curr, 15);
    sched_advance(&s);
    CHECK_EQ(s.curr, 0);
    sched_free(&s);
}

/* d = 0: spike xuat hien o tick ke tiep. */
static void test_d0_next_tick(void)
{
    ranc_config cfg;
    profiler_t p;
    scheduler s;
    uint64_t word[4];

    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&p, 1), RANC_OK);
    CHECK_EQ(sched_init(&s, &cfg, &p, 0), RANC_OK);

    CHECK_EQ(sched_write(&s, 7, 0), SCHED_WRITTEN); /* slot (15+1+0)%16 = 0 */
    CHECK_EQ(sched_read_current(&s, word), RANC_OK);  /* curr = 15 */
    CHECK_EQ(bitvec_get(word, 7), 0);

    sched_advance(&s);                                /* curr = 0 */
    CHECK_EQ(sched_read_current(&s, word), RANC_OK);
    CHECK_EQ(bitvec_get(word, 7), 1);
    CHECK_EQ(sched_clear_current(&s), RANC_OK);
    CHECK_EQ(sched_read_current(&s, word), RANC_OK);
    CHECK_EQ(bitvec_get(word, 7), 0);

    CHECK_EQ(prof_total_count(&p, PROF_SCHED_WRITE), 1);
    CHECK_EQ(prof_total_bits(&p, PROF_SCHED_WRITE), 1);
    CHECK_EQ(prof_total_count(&p, PROF_SCHED_READ), 3);
    CHECK_EQ(prof_total_bits(&p, PROF_SCHED_READ), 3 * 256);
    CHECK_EQ(prof_total_count(&p, PROF_SCHED_CLEAR), 1);
    CHECK_EQ(prof_total_bits(&p, PROF_SCHED_CLEAR), 256);

    sched_free(&s);
    prof_free(&p);
}

/* d = 14 roi vao word ngay truoc curr: con 15 tick nua moi toi. */
static void test_d14_far(void)
{
    ranc_config cfg;
    scheduler s;
    uint64_t word[4];
    int t;
    ranc_config_default(&cfg);
    CHECK_EQ(sched_init(&s, &cfg, NULL, 0), RANC_OK);
    sched_advance(&s); /* curr = 0 */
    CHECK_EQ(sched_write(&s, 255, 14), SCHED_WRITTEN); /* slot 15 */
    for (t = 0; t < 14; t++) {
        sched_advance(&s);
        sched_read_current(&s, word);
        CHECK_EQ(bitvec_get(word, 255), 0);
    }
    sched_advance(&s); /* curr = 15 */
    CHECK_EQ(s.curr, 15);
    sched_read_current(&s, word);
    CHECK_EQ(bitvec_get(word, 255), 1);
    sched_free(&s);
}

/* d = 15 trung voi word dang xu ly -> bo. */
static void test_d15_drop_current(void)
{
    ranc_config cfg;
    profiler_t p;
    scheduler s;
    uint64_t word[4];
    int slot;
    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&p, 1), RANC_OK);
    CHECK_EQ(sched_init(&s, &cfg, &p, 0), RANC_OK);
    CHECK_EQ(sched_write(&s, 3, 15), SCHED_DROP_CURRENT);
    /* khong word nao bi dat */
    for (slot = 0; slot < 16; slot++) {
        sched_advance(&s);
        sched_read_current(&s, word);
        CHECK_EQ(bitvec_get(word, 3), 0);
    }
    CHECK_EQ(prof_total_count(&p, PROF_SCHED_WRITE), 0);
    CHECK_EQ(sched_write(&s, 3, 16), RANC_ERR_RANGE);
    CHECK_EQ(sched_write(&s, 256, 0), RANC_ERR_RANGE);
    sched_free(&s);
    prof_free(&p);
}

/* Ghi trung bit -> DROP_DUP, khong dem them. */
static void test_duplicate(void)
{
    ranc_config cfg;
    profiler_t p;
    scheduler s;
    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&p, 1), RANC_OK);
    CHECK_EQ(sched_init(&s, &cfg, &p, 0), RANC_OK);
    CHECK_EQ(sched_write(&s, 42, 2), SCHED_WRITTEN);
    CHECK_EQ(sched_write(&s, 42, 2), SCHED_DROP_DUP);
    CHECK_EQ(sched_write(&s, 43, 2), SCHED_WRITTEN);
    CHECK_EQ(sched_write(&s, 42, 3), SCHED_WRITTEN);
    CHECK_EQ(prof_total_count(&p, PROF_SCHED_WRITE), 3);
    sched_free(&s);
    prof_free(&p);
}

/* Goi loi: ma am, khong dem, khong doi curr. */
static void test_errors_keep_state(void)
{
    ranc_config cfg;
    profiler_t p;
    scheduler s;
    uint64_t word[4];
    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&p, 1), RANC_OK);
    CHECK_EQ(sched_init(&s, &cfg, &p, 0), RANC_OK);
    CHECK_EQ(sched_read_current(&s, NULL), RANC_ERR_ARG);
    CHECK_EQ(sched_read_current(NULL, word), RANC_ERR_ARG);
    CHECK_EQ(sched_clear_current(NULL), RANC_ERR_ARG);
    CHECK_EQ(sched_write(NULL, 0, 0), RANC_ERR_ARG);
    CHECK_EQ(sched_write(&s, 0, 99), RANC_ERR_RANGE);
    CHECK_EQ(s.curr, 15);
    CHECK_EQ(prof_total_count(&p, PROF_SCHED_READ), 0);
    CHECK_EQ(prof_total_count(&p, PROF_SCHED_WRITE), 0);
    CHECK_EQ(prof_total_count(&p, PROF_SCHED_CLEAR), 0);
    sched_free(&s);
    prof_free(&p);
}

int main(void)
{
    printf("test_scheduler\n");
    RUN(test_initial_state);
    RUN(test_d0_next_tick);
    RUN(test_d14_far);
    RUN(test_d15_drop_current);
    RUN(test_duplicate);
    RUN(test_errors_keep_state);
    return TEST_RESULT();
}
