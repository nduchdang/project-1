/* Test NoC (T22): dinh tuyen XY, so hop, tick giao, bo packet, dem. */
#include <stdint.h>
#include <stdio.h>

#include "grid.h"
#include "noc.h"
#include "output_bus.h"
#include "profiler.h"
#include "ranc_config.h"
#include "ranc_status.h"
#include "scheduler.h"
#include "bitvec.h"
#include "test_util.h"

/* Luoi mac dinh 4 x 3, A = 256, T = 16, bits = 9 -> packet 30 bit. */
typedef struct {
    ranc_config cfg;
    profiler_t prof;
    ranc_grid g;
    output_bus bus;
} env;

static void env_init(env *e)
{
    ranc_config_default(&e->cfg);
    CHECK_EQ(prof_init(&e->prof, 12), RANC_OK);
    CHECK_EQ(grid_init(&e->g, &e->cfg, &e->prof), RANC_OK);
    output_bus_init(&e->bus);
}

static void env_free(env *e)
{
    output_bus_free(&e->bus);
    grid_free(&e->g);
    prof_free(&e->prof);
}

static void test_packet_bits(void)
{
    ranc_config cfg;
    ranc_packet p = {-3, 1, 0, 0};
    ranc_config_default(&cfg);
    CHECK_EQ(noc_packet_bits(&cfg), 30);
    CHECK_EQ(noc_hops(&p), 4);
    cfg.bits = 12;
    cfg.num_axons = 1024;
    CHECK_EQ(noc_packet_bits(&cfg), 12 + 12 + 10 + 4);
}

/* (3,0) gui offset (-3,+1) -> dich (0,1) = core 4, 4 hop:
 * (3,0)->(2,0)->(1,0)->(0,0) theo X, roi (0,0)->(0,1) theo Y.
 * Hop dem tren o vua roi khoi: core 3, 2, 1, 0 moi o 1 lan. */
static void test_xy_route_4_hops(void)
{
    env e;
    ranc_packet p = {-3, 1, 7, 0};
    uint64_t cur[4] = {0};
    uint32_t c;

    env_init(&e);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 3, &p, &e.bus), SCHED_WRITTEN);
    CHECK_EQ(prof_count(&e.prof, 3, PROF_PKT_SEND), 1);
    CHECK_EQ(prof_bits(&e.prof, 3, PROF_PKT_SEND), 30);
    CHECK_EQ(prof_total_count(&e.prof, PROF_PKT_SEND), 1);
    for (c = 0; c < 4; c++) {
        CHECK_EQ(prof_count(&e.prof, c, PROF_PKT_HOP), 1);
    }
    CHECK_EQ(prof_total_count(&e.prof, PROF_PKT_HOP), 4);
    CHECK_EQ(prof_total_bits(&e.prof, PROF_PKT_HOP), 4 * 30);
    CHECK_EQ(prof_count(&e.prof, 4, PROF_PKT_DELIVER), 1);
    CHECK_EQ(prof_total_count(&e.prof, PROF_PKT_DELIVER), 1);
    CHECK_EQ(prof_count(&e.prof, 4, PROF_SCHED_WRITE), 1);

    /* delay 0: spike thay o tick ke tiep (sau 1 lan advance) */
    sched_advance(&e.g.cores[4].sched);
    CHECK_EQ(sched_read_current(&e.g.cores[4].sched, cur), RANC_OK);
    CHECK_EQ(bitvec_get(cur, 7), 1);
    env_free(&e);
}

/* Y truoc X khong duoc dung: (0,2) gui (+2,-2) -> hop tren 8, 9, 10, 6. */
static void test_x_before_y(void)
{
    env e;
    ranc_packet p = {2, -2, 0, 0};
    env_init(&e);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 8, &p, &e.bus), SCHED_WRITTEN);
    CHECK_EQ(prof_count(&e.prof, 8, PROF_PKT_HOP), 1);
    CHECK_EQ(prof_count(&e.prof, 9, PROF_PKT_HOP), 1);
    CHECK_EQ(prof_count(&e.prof, 10, PROF_PKT_HOP), 1);
    CHECK_EQ(prof_count(&e.prof, 6, PROF_PKT_HOP), 1);
    CHECK_EQ(prof_count(&e.prof, 4, PROF_PKT_HOP), 0); /* khong di theo Y truoc */
    CHECK_EQ(prof_count(&e.prof, 2, PROF_PKT_DELIVER), 1);
    env_free(&e);
}

/* Gui cho chinh minh: 0 hop. Delay d -> spike o tick t + 1 + d. */
static void test_delivery_tick(void)
{
    env e;
    ranc_packet p = {0, 0, 5, 3};
    uint64_t cur[4];
    uint32_t t;
    env_init(&e);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &p, &e.bus), SCHED_WRITTEN);
    CHECK_EQ(prof_total_count(&e.prof, PROF_PKT_HOP), 0);
    for (t = 0; t < 5; t++) {
        sched_advance(&e.g.cores[0].sched);
        CHECK_EQ(sched_read_current(&e.g.cores[0].sched, cur), RANC_OK);
        CHECK_EQ(bitvec_get(cur, 5), t == 3);
    }
    env_free(&e);
}

/* d = T-1 = 15: roi vao word dang xu ly -> bo; trung lap -> bo.
 * Van dem SEND/DELIVER (packet da di tren mang), khong dem SCHED_WRITE. */
static void test_drops(void)
{
    env e;
    ranc_packet late = {1, 0, 2, 15};
    ranc_packet p0 = {1, 0, 2, 0};
    env_init(&e);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &late, &e.bus), SCHED_DROP_CURRENT);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &p0, &e.bus), SCHED_WRITTEN);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &p0, &e.bus), SCHED_DROP_DUP);
    CHECK_EQ(prof_count(&e.prof, 0, PROF_PKT_SEND), 3);
    CHECK_EQ(prof_count(&e.prof, 1, PROF_PKT_DELIVER), 3);
    CHECK_EQ(prof_count(&e.prof, 1, PROF_SCHED_WRITE), 1);
    env_free(&e);
}

/* Dich la output bus: giao vao 'out', van dem hop. */
static void test_output_bus_delivery(void)
{
    env e;
    ranc_packet p = {0, 2, 3, 0}; /* axon (cong) 3, delay 0 */
    env_init(&e);
    e.g.cores[8].is_output_bus = 1; /* (0,2) */
    e.g.cores[8].num_outputs = 10;
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &p, &e.bus), SCHED_WRITTEN);
    CHECK_EQ(output_bus_count(&e.bus), 1);
    CHECK_EQ(e.bus.ids[0], 3);
    CHECK_EQ(prof_total_count(&e.prof, PROF_PKT_HOP), 2);
    CHECK_EQ(prof_count(&e.prof, 8, PROF_PKT_DELIVER), 1);
    CHECK_EQ(prof_count(&e.prof, 8, PROF_SCHED_WRITE), 0);

    /* cong >= num_outputs, hoac khong co bo dem -> loi, khong dem */
    p.axon = 10; /* >= num_outputs */
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &p, &e.bus), RANC_ERR_RANGE);
    p.axon = 1;
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &p, NULL), RANC_ERR_ARG);
    CHECK_EQ(prof_total_count(&e.prof, PROF_PKT_SEND), 1);
    env_free(&e);
}

/* Loi: khong dem, khong giao. */
static void test_errors_not_counted(void)
{
    env e;
    ranc_packet out_x = {-1, 0, 0, 0};
    ranc_packet out_y = {0, 3, 0, 0};
    ranc_packet bad_axon = {1, 0, 256, 0};
    ranc_packet bad_delay = {1, 0, 0, 16};
    ranc_packet ok = {1, 0, 0, 0};
    uint32_t ev;
    env_init(&e);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &out_x, &e.bus), RANC_ERR_RANGE);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &out_y, &e.bus), RANC_ERR_RANGE);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &bad_axon, &e.bus), RANC_ERR_RANGE);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, &bad_delay, &e.bus), RANC_ERR_RANGE);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 12, &ok, &e.bus), RANC_ERR_RANGE);
    CHECK_EQ(noc_send(NULL, &e.cfg, 0, &ok, &e.bus), RANC_ERR_ARG);
    CHECK_EQ(noc_send(&e.g, NULL, 0, &ok, &e.bus), RANC_ERR_ARG);
    CHECK_EQ(noc_send(&e.g, &e.cfg, 0, NULL, &e.bus), RANC_ERR_ARG);
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        CHECK_EQ(prof_total_count(&e.prof, (prof_ev)ev), 0);
    }
    env_free(&e);
}

int main(void)
{
    printf("test_noc\n");
    RUN(test_packet_bits);
    RUN(test_xy_route_4_hops);
    RUN(test_x_before_y);
    RUN(test_delivery_tick);
    RUN(test_drops);
    RUN(test_output_bus_delivery);
    RUN(test_errors_not_counted);
    return TEST_RESULT();
}
