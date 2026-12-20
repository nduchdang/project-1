/* Test core_controller_tick (T19).
 *
 * Luoi 2 x 1: core (0,0) chay model, o (1,0) la output bus (2 cong).
 * Cau hinh nho: A = 4 axon, N = 2 neuron, W = 2 loai weight, bits = 9.
 *
 * Vi du tinh tay (4 axon x 2 neuron):
 *   Loai axon:  [0, 1, 0, 1]
 *   Spike vao:  [1, 1, 0, 1]  (axon 0, 1, 3)
 *
 *   Neuron 0: conn = axon 0, 1; w[0] = 2, w[1] = 1; v = 0, leak = 0,
 *     th_pos = 3, th_neg = -5, v_reset = 0, reset_mode = 0.
 *     AND: conn 0b0011 & spike 0b1011 = 0b0011 -> axon 0 (w=2), axon 1 (w=1).
 *     v = 0 + 2 + 1 + 0 = 3 >= 3 -> BAN; reset tuyet doi: v = 0.
 *     Dich: dx = 1, dy = 0 -> output bus, cong dst_axon = 1.
 *     ADD: 2 weight + 1 leak = 3 phep.
 *
 *   Neuron 1: conn = axon 3; w[0] = 1, w[1] = -1; v = 0, leak = 0,
 *     th_pos = 5, th_neg = -5.
 *     AND: 0b1000 & 0b1011 = 0b1000 -> axon 3 (loai 1, w = -1).
 *     v = 0 - 1 + 0 = -1 -> khong ban, khong reset; v cuoi = -1.
 *     ADD: 1 weight + 1 leak = 2 phep.
 *
 *   Tong: AND 2 phep x 4 bit = 8 bit; 3 phep cong weight (+ 2 leak = 5 ADD,
 *   45 bit); 1 neuron ban -> output bus nhan 1 spike (cong 1).
 *   SRAM_READ = N = 2 dong; SRAM_WRITE = 2 dong (full_row);
 *   SCHED_READ = 1, SCHED_CLEAR = 1 moi tick.
 *   Spike ra output bus di qua NoC: PKT_SEND 1, PKT_HOP 1, PKT_DELIVER 1. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "bitvec.h"
#include "core_controller.h"
#include "csram_row.h"
#include "grid.h"
#include "output_bus.h"
#include "profiler.h"
#include "ranc_config.h"
#include "ranc_status.h"
#include "test_util.h"

static void small_cfg(ranc_config *cfg, uint32_t num_neurons)
{
    char n[16];
    ranc_config_default(cfg);
    snprintf(n, sizeof(n), "%u", num_neurons);
    CHECK_EQ(ranc_config_set(cfg, "num_axons", "4"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "num_neurons", n), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "num_weights", "2"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "bits", "9"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "num_cores_x", "2"), RANC_OK);
    CHECK_EQ(ranc_config_set(cfg, "num_cores_y", "1"), RANC_OK);
    CHECK_EQ(ranc_config_validate(cfg), RANC_OK);
}

/* Ghi dong r vao CSRAM khong dem (giong luc nap model). */
static void put_row(ranc_core *c, const ranc_config *cfg, uint32_t idx,
                    const csram_row_t *r)
{
    uint64_t *dst = core_sram_row_mut(&c->sram, idx);
    CHECK(dst != NULL);
    if (dst != NULL) {
        CHECK_EQ(csram_row_encode(cfg, r, dst), RANC_OK);
    }
}

static csram_row_t get_row(ranc_core *c, const ranc_config *cfg, uint32_t idx)
{
    csram_row_t r;
    csram_row_default(&r);
    CHECK_EQ(csram_row_decode(cfg, core_sram_row_mut(&c->sram, idx), &r),
             RANC_OK);
    return r;
}

/* Nap vi du 4 x 2 vao core (0,0), (1,0) thanh output bus, dat spike
 * cho axon 0, 1, 3 roi advance (vai tro cua sim_run). */
static void setup_example(ranc_grid *g, const ranc_config *cfg)
{
    ranc_core *c = &g->cores[0];
    ranc_core *ob = &g->cores[1];
    csram_row_t n0, n1;

    c->axon_type[0] = 0;
    c->axon_type[1] = 1;
    c->axon_type[2] = 0;
    c->axon_type[3] = 1;

    csram_row_default(&n0);
    bitvec_set(n0.conn, 0, 1);
    bitvec_set(n0.conn, 1, 1);
    n0.weights[0] = 2;
    n0.weights[1] = 1;
    n0.th_pos = 3;
    n0.th_neg = -5;
    n0.dx = 1;
    n0.dy = 0;
    n0.dst_axon = 1;

    csram_row_default(&n1);
    bitvec_set(n1.conn, 3, 1);
    n1.weights[0] = 1;
    n1.weights[1] = -1;
    n1.th_pos = 5;
    n1.th_neg = -5;
    n1.dx = 1;
    n1.dy = 0;
    n1.dst_axon = 0;

    put_row(c, cfg, 0, &n0);
    put_row(c, cfg, 1, &n1);
    c->num_neurons_used = 2;

    ob->is_output_bus = 1;
    ob->num_outputs = 2;

    CHECK_EQ(sched_write(&c->sched, 0, 0), SCHED_WRITTEN);
    CHECK_EQ(sched_write(&c->sched, 1, 0), SCHED_WRITTEN);
    CHECK_EQ(sched_write(&c->sched, 3, 0), SCHED_WRITTEN);
    sched_advance(&c->sched);
}

static void test_example_full_row(void)
{
    ranc_config cfg;
    profiler_t prof;
    ranc_grid g;
    output_bus bus;
    uint64_t cur[1];
    csram_row_t r0, r1;
    uint32_t row_bits;

    small_cfg(&cfg, 2);
    row_bits = csram_row_bits(&cfg);
    CHECK_EQ(prof_init(&prof, 2), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &prof), RANC_OK);
    output_bus_init(&bus);
    setup_example(&g, &cfg);

    CHECK_EQ(core_controller_tick(&g, &g.cores[0], &cfg, 0, &bus), RANC_OK);

    /* 1 neuron ban -> output bus cong 1 */
    CHECK_EQ(output_bus_count(&bus), 1);
    if (output_bus_count(&bus) == 1) {
        CHECK_EQ(bus.ids[0], 1);
    }

    /* v sau tick da ghi lai SRAM */
    r0 = get_row(&g.cores[0], &cfg, 0);
    r1 = get_row(&g.cores[0], &cfg, 1);
    CHECK_EQ(r0.v, 0);
    CHECK_EQ(r1.v, -1);
    CHECK_EQ(r0.th_pos, 3); /* cac truong khac giu nguyen */
    CHECK_EQ(r1.weights[1], -1);

    /* so lieu dem */
    CHECK_EQ(prof_count(&prof, 0, PROF_SRAM_READ), 2);          /* = N */
    CHECK_EQ(prof_bits(&prof, 0, PROF_SRAM_READ), 2 * row_bits);
    CHECK_EQ(prof_count(&prof, 0, PROF_SRAM_WRITE), 2);
    CHECK_EQ(prof_bits(&prof, 0, PROF_SRAM_WRITE), 2 * row_bits);
    CHECK_EQ(prof_count(&prof, 0, PROF_SCHED_READ), 1);
    CHECK_EQ(prof_count(&prof, 0, PROF_SCHED_CLEAR), 1);
    CHECK_EQ(prof_count(&prof, 0, PROF_OP_AND), 2);
    CHECK_EQ(prof_bits(&prof, 0, PROF_OP_AND), 8);              /* = N * A */
    CHECK_EQ(prof_count(&prof, 0, PROF_OP_ADD), 5);             /* 3 + 2 leak */
    CHECK_EQ(prof_bits(&prof, 0, PROF_OP_ADD), 5 * 9);
    /* spike ra output bus cung di qua NoC: (0,0) -> (1,0) = 1 hop */
    CHECK_EQ(prof_count(&prof, 0, PROF_PKT_SEND), 1);
    CHECK_EQ(prof_count(&prof, 0, PROF_PKT_HOP), 1);
    CHECK_EQ(prof_count(&prof, 1, PROF_PKT_DELIVER), 1);

    /* o output bus khong bi dem gi */
    CHECK_EQ(prof_count(&prof, 1, PROF_SRAM_READ), 0);

    /* word hien tai da bi xoa */
    cur[0] = 0xFFu;
    CHECK_EQ(sched_read_current(&g.cores[0].sched, cur), RANC_OK);
    CHECK_EQ(cur[0], 0);

    output_bus_free(&bus);
    grid_free(&g);
    prof_free(&prof);
}

/* Tick thu 2 khong co spike: khong ai ban, chi cong leak (= 0). */
static void test_second_tick_idle(void)
{
    ranc_config cfg;
    profiler_t prof;
    ranc_grid g;
    output_bus bus;

    small_cfg(&cfg, 2);
    CHECK_EQ(prof_init(&prof, 2), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &prof), RANC_OK);
    output_bus_init(&bus);
    setup_example(&g, &cfg);

    CHECK_EQ(core_controller_tick(&g, &g.cores[0], &cfg, 0, &bus), RANC_OK);
    CHECK_EQ(output_bus_flush(&bus, 0, NULL), RANC_OK);
    sched_advance(&g.cores[0].sched);
    CHECK_EQ(core_controller_tick(&g, &g.cores[0], &cfg, 1, &bus), RANC_OK);

    CHECK_EQ(output_bus_count(&bus), 0);
    CHECK_EQ(get_row(&g.cores[0], &cfg, 1).v, -1);
    CHECK_EQ(prof_count(&prof, 0, PROF_SRAM_READ), 4);
    CHECK_EQ(prof_count(&prof, 0, PROF_SCHED_READ), 2);
    CHECK_EQ(prof_count(&prof, 0, PROF_SCHED_CLEAR), 2);
    CHECK_EQ(prof_bits(&prof, 0, PROF_OP_AND), 16);
    CHECK_EQ(prof_count(&prof, 0, PROF_OP_ADD), 5 + 2); /* tick 2: 2 leak */

    output_bus_free(&bus);
    grid_free(&g);
    prof_free(&prof);
}

/* writeback = potential: ghi lai chi truong v (bits = 9 bit moi dong). */
static void test_writeback_potential(void)
{
    ranc_config cfg;
    profiler_t prof;
    ranc_grid g;
    output_bus bus;
    csram_row_t r1;

    small_cfg(&cfg, 2);
    CHECK_EQ(ranc_config_set(&cfg, "writeback", "potential"), RANC_OK);
    CHECK_EQ(prof_init(&prof, 2), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &prof), RANC_OK);
    output_bus_init(&bus);
    setup_example(&g, &cfg);

    CHECK_EQ(core_controller_tick(&g, &g.cores[0], &cfg, 0, &bus), RANC_OK);

    CHECK_EQ(prof_count(&prof, 0, PROF_SRAM_WRITE), 2);
    CHECK_EQ(prof_bits(&prof, 0, PROF_SRAM_WRITE), 2 * 9);
    CHECK_EQ(get_row(&g.cores[0], &cfg, 0).v, 0);
    r1 = get_row(&g.cores[0], &cfg, 1);
    CHECK_EQ(r1.v, -1);
    CHECK_EQ(r1.th_pos, 5);
    CHECK_EQ(r1.weights[1], -1);
    CHECK(bitvec_get(r1.conn, 3) == 1);
    CHECK_EQ(output_bus_count(&bus), 1);

    output_bus_free(&bus);
    grid_free(&g);
    prof_free(&prof);
}

/* row_scan: all quet N dong, used chi quet num_neurons_used dong.
 * N = 4, model dung 2 dong; dong 2, 3 la dong mac dinh (khong ban). */
static void test_row_scan(void)
{
    ranc_config cfg;
    profiler_t prof;
    ranc_grid g;
    output_bus bus;
    int used;

    for (used = 0; used <= 1; used++) {
        small_cfg(&cfg, 4);
        CHECK_EQ(ranc_config_set(&cfg, "row_scan", used ? "used" : "all"),
                 RANC_OK);
        CHECK_EQ(prof_init(&prof, 2), RANC_OK);
        CHECK_EQ(grid_init(&g, &cfg, &prof), RANC_OK);
        output_bus_init(&bus);
        setup_example(&g, &cfg);

        CHECK_EQ(core_controller_tick(&g, &g.cores[0], &cfg, 0, &bus),
                 RANC_OK);
        CHECK_EQ(prof_count(&prof, 0, PROF_SRAM_READ), used ? 2 : 4);
        CHECK_EQ(prof_count(&prof, 0, PROF_SRAM_WRITE), used ? 2 : 4);
        CHECK_EQ(prof_bits(&prof, 0, PROF_OP_AND), used ? 2 * 4 : 4 * 4);
        CHECK_EQ(prof_count(&prof, 0, PROF_OP_ADD), used ? 5 : 5 + 2);
        CHECK_EQ(prof_count(&prof, 0, PROF_SCHED_READ), 1);
        CHECK_EQ(output_bus_count(&bus), 1);

        output_bus_free(&bus);
        grid_free(&g);
        prof_free(&prof);
    }
}

/* Neuron ban toi core thuong: NoC ghi vao scheduler cua core dich. */
static void test_fire_to_core_uses_noc(void)
{
    ranc_config cfg;
    profiler_t prof;
    ranc_grid g;
    output_bus bus;
    uint64_t cur[1];

    small_cfg(&cfg, 2);
    CHECK_EQ(prof_init(&prof, 2), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &prof), RANC_OK);
    output_bus_init(&bus);
    setup_example(&g, &cfg);
    g.cores[1].is_output_bus = 0; /* (1,0) thanh core thuong */
    g.cores[1].num_outputs = 0;

    CHECK_EQ(core_controller_tick(&g, &g.cores[0], &cfg, 0, &bus), RANC_OK);
    CHECK_EQ(output_bus_count(&bus), 0);
    CHECK_EQ(prof_count(&prof, 1, PROF_SCHED_WRITE), 1);
    CHECK_EQ(prof_count(&prof, 1, PROF_PKT_DELIVER), 1);

    /* dst_tick = 0 -> core (1,0) thay spike o axon 1 sau 1 lan advance */
    sched_advance(&g.cores[1].sched);
    CHECK_EQ(sched_read_current(&g.cores[1].sched, cur), RANC_OK);
    CHECK_EQ(cur[0], 0x2u);

    output_bus_free(&bus);
    grid_free(&g);
    prof_free(&prof);
}

static void test_errors(void)
{
    ranc_config cfg;
    ranc_grid g;
    output_bus bus;

    small_cfg(&cfg, 2);
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    output_bus_init(&bus);

    CHECK_EQ(core_controller_tick(NULL, &g.cores[0], &cfg, 0, &bus),
             RANC_ERR_ARG);
    CHECK_EQ(core_controller_tick(&g, NULL, &cfg, 0, &bus), RANC_ERR_ARG);
    CHECK_EQ(core_controller_tick(&g, &g.cores[0], NULL, 0, &bus),
             RANC_ERR_ARG);

    /* o output bus: khong lam gi */
    g.cores[1].is_output_bus = 1;
    g.cores[1].num_outputs = 2;
    CHECK_EQ(core_controller_tick(&g, &g.cores[1], &cfg, 0, &bus), RANC_OK);

    /* ban ra output bus nhung khong co bo dem 'out' */
    setup_example(&g, &cfg);
    CHECK_EQ(core_controller_tick(&g, &g.cores[0], &cfg, 0, NULL),
             RANC_ERR_ARG);

    output_bus_free(&bus);
    grid_free(&g);
}

int main(void)
{
    printf("test_core_controller\n");
    RUN(test_example_full_row);
    RUN(test_second_tick_idle);
    RUN(test_writeback_potential);
    RUN(test_row_scan);
    RUN(test_fire_to_core_uses_noc);
    RUN(test_errors);
    return TEST_RESULT();
}
