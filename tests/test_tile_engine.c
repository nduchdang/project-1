/* Test tinh theo tile va nhieu compute unit (T34, E1/E2):
 *  - cau hinh mac dinh: 66050 chu ky / tick / core (cong thuc 2.4 cua luan van);
 *  - core 4 axon x 2 neuron, tile 2 x 2: so lan goi, bit, chu ky tinh tay;
 *  - axon_scan = active bo qua tile khong co spike;
 *  - moi to hop tile x P x chien luoc cho output giong RANC goc;
 *  - axon_scan = all: tong bit doc/ghi va so phep toan khong phu thuoc tile. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bitvec.h"
#include "core_controller.h"
#include "core_sram.h"
#include "csram_row.h"
#include "grid.h"
#include "model_json.h"
#include "profiler.h"
#include "ranc_config.h"
#include "ranc_status.h"
#include "sim.h"
#include "test_util.h"

#define OUT_TMP "build/test_tile_out.txt"

static void test_default_66050_cycles(void)
{
    ranc_config cfg;
    profiler_t p;
    ranc_grid g;

    ranc_config_default(&cfg);
    cfg.num_cores_x = 1;
    cfg.num_cores_y = 1;
    CHECK_EQ(prof_init(&p, 1), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &p), RANC_OK);
    CHECK_EQ(sim_run_fp(&g, &cfg, &p, NULL, 1, NULL), RANC_OK);
    CHECK_EQ(prof_sim_cycles(&p), 66050);
    CHECK_EQ(prof_calls(&p, 0, PROF_CALL_LOAD), 256);
    CHECK_EQ(prof_calls(&p, 0, PROF_CALL_COMPUTE), 256);
    CHECK_EQ(prof_calls(&p, 0, PROF_CALL_STORE), 256);
    CHECK_EQ(prof_cycles(&p, 0, PROF_CALL_COMPUTE), 256 * 256);
    CHECK_EQ(prof_total_cu_busy(&p), 256 * 256);
    grid_free(&g);
    prof_free(&p);
}

/* Core 4 axon x 2 neuron, loai axon [0,1,0,1], weight [2,-1,0,0].
 * n0 noi axon 0,1,3; n1 noi axon 1,2; nguong 1, leak 0. */
static void small_core(ranc_config *cfg, profiler_t *p, ranc_grid *g)
{
    static const uint32_t conn[2][4] = {{1, 1, 0, 1}, {0, 1, 1, 0}};
    ranc_core *c;
    uint32_t k, i;

    CHECK_EQ(prof_init(p, 1), RANC_OK);
    CHECK_EQ(grid_init(g, cfg, p), RANC_OK);
    c = grid_core(g, 0, 0);
    for (i = 0; i < 4; i++) {
        c->axon_type[i] = (uint8_t)(i % 2u);
    }
    c->num_neurons_used = 2;
    for (k = 0; k < 2; k++) {
        csram_row_t r;
        csram_row_default(&r);
        for (i = 0; i < 4; i++) {
            bitvec_set(r.conn, i, (int)conn[k][i]);
        }
        r.weights[0] = 2;
        r.weights[1] = -1;
        r.th_pos = 100; /* khong ban: xem duoc V */
        r.th_neg = -100;
        CHECK_EQ(csram_row_encode(cfg, &r, core_sram_row_mut(&c->sram, k)),
                 RANC_OK);
    }
}

static void small_cfg(ranc_config *cfg)
{
    ranc_config_default(cfg);
    cfg->num_axons = 4;
    cfg->num_neurons = 2;
    cfg->num_cores_x = 1;
    cfg->num_cores_y = 1;
    cfg->tile_neurons = 2;
    cfg->tile_axons = 2;
}

static int32_t potential(const ranc_config *cfg, ranc_core *c, uint32_t row)
{
    csram_row_t r;
    CHECK_EQ(csram_row_decode(cfg, core_sram_row_mut(&c->sram, row), &r),
             RANC_OK);
    return r.v;
}

/* Bom spike vao cac axon 'mask' roi chay 1 tick. */
static void one_tick(ranc_config *cfg, profiler_t *p, ranc_grid *g,
                     uint32_t mask)
{
    ranc_core *c = grid_core(g, 0, 0);
    output_bus bus;
    uint32_t i;

    output_bus_init(&bus);
    for (i = 0; i < 4; i++) {
        if ((mask >> i) & 1u) {
            CHECK_EQ(sched_write(&c->sched, i, 0), RANC_OK);
        }
    }
    prof_set_tick(p, 1);
    sched_advance(&c->sched);
    CHECK_EQ(core_controller_tick(g, c, cfg, 1, &bus), RANC_OK);
    output_bus_free(&bus);
}

static void test_tile_2x2_by_hand(void)
{
    ranc_config cfg;
    profiler_t p;
    ranc_grid g;
    uint32_t rb, cu;

    for (cu = 1; cu <= 4; cu *= 2) {
        uint64_t batches = cu == 1 ? 2 : 1; /* ceil(2 neuron / P) */
        small_cfg(&cfg);
        cfg.num_compute_units = cu;
        rb = csram_row_bits(&cfg);
        small_core(&cfg, &p, &g);
        one_tick(&cfg, &p, &g, 0xBu); /* spike [1,1,0,1] */

        /* n0: 2 - 1 - 1 = 0; n1: -1 */
        CHECK_EQ(potential(&cfg, grid_core(&g, 0, 0), 0), 0);
        CHECK_EQ(potential(&cfg, grid_core(&g, 0, 0), 1), -1);

        /* 1 nhom, 2 tile: 2 load, 2 compute, 1 store */
        CHECK_EQ(prof_calls(&p, 0, PROF_CALL_LOAD), 2);
        CHECK_EQ(prof_calls(&p, 0, PROF_CALL_COMPUTE), 2);
        CHECK_EQ(prof_calls(&p, 0, PROF_CALL_STORE), 1);
        /* moi load doc 2 dong; tong bit = 2 dong day du */
        CHECK_EQ(prof_count(&p, 0, PROF_SRAM_READ), 4);
        CHECK_EQ(prof_bits(&p, 0, PROF_SRAM_READ), 2 * rb);
        CHECK_EQ(prof_count(&p, 0, PROF_SRAM_WRITE), 2);
        CHECK_EQ(prof_bits(&p, 0, PROF_SRAM_WRITE), 2 * rb);
        /* AND: 2 neuron x 2 tile, rong 2 bit; ADD: 3 + 1 weight + 2 leak */
        CHECK_EQ(prof_count(&p, 0, PROF_OP_AND), 4);
        CHECK_EQ(prof_bits(&p, 0, PROF_OP_AND), 8);
        CHECK_EQ(prof_count(&p, 0, PROF_OP_ADD), 6);
        /* chu ky: load 4, compute 2 tile x batches x 2 axon, store 2, them 2 */
        CHECK_EQ(prof_cycles(&p, 0, PROF_CALL_COMPUTE), 4 * batches);
        CHECK_EQ(prof_sim_cycles(&p), 4 + 4 * batches + 2 + 2);
        CHECK_EQ(prof_total_cu_busy(&p), 8);
        grid_free(&g);
        prof_free(&p);
    }
}

static void test_active_skips_tiles(void)
{
    ranc_config cfg;
    profiler_t p;
    ranc_grid g;
    uint32_t rb;

    /* spike chi o axon 1 -> tile [2,4) bi bo qua */
    small_cfg(&cfg);
    cfg.axon_scan = RANC_AXON_SCAN_ACTIVE;
    rb = csram_row_bits(&cfg);
    small_core(&cfg, &p, &g);
    one_tick(&cfg, &p, &g, 0x2u);
    CHECK_EQ(potential(&cfg, grid_core(&g, 0, 0), 0), -1);
    CHECK_EQ(potential(&cfg, grid_core(&g, 0, 0), 1), -1);
    CHECK_EQ(prof_calls(&p, 0, PROF_CALL_LOAD), 1);
    CHECK_EQ(prof_calls(&p, 0, PROF_CALL_COMPUTE), 1);
    CHECK_EQ(prof_count(&p, 0, PROF_SRAM_READ), 2);
    CHECK_EQ(prof_bits(&p, 0, PROF_SRAM_READ), 2 * (rb - 2));
    CHECK_EQ(prof_bits(&p, 0, PROF_SRAM_WRITE), 2 * (rb - 2));
    CHECK_EQ(prof_bits(&p, 0, PROF_OP_AND), 2); /* 1 axon co spike / neuron */
    /* load 2, compute 2 neuron x 1 axon, store 2, them 2 */
    CHECK_EQ(prof_sim_cycles(&p), 8);
    grid_free(&g);
    prof_free(&p);

    /* khong co spike: chi doc phan tham so, khong AND, van cong leak */
    small_core(&cfg, &p, &g);
    one_tick(&cfg, &p, &g, 0);
    CHECK_EQ(prof_calls(&p, 0, PROF_CALL_LOAD), 1);
    CHECK_EQ(prof_calls(&p, 0, PROF_CALL_COMPUTE), 1);
    CHECK_EQ(prof_bits(&p, 0, PROF_SRAM_READ), 2 * (rb - 4));
    CHECK_EQ(prof_count(&p, 0, PROF_OP_AND), 0);
    CHECK_EQ(prof_count(&p, 0, PROF_OP_ADD), 2);
    grid_free(&g);
    prof_free(&p);
}

static int files_equal(const char *a, const char *b)
{
    FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
    int ca = 0, cb = 0;
    while (fa != NULL && fb != NULL && ca == cb && ca != EOF) {
        ca = fgetc(fa);
        cb = fgetc(fb);
    }
    if (fa != NULL) fclose(fa);
    if (fb != NULL) fclose(fb);
    return fa != NULL && fb != NULL && ca == cb;
}

/* Chay fixture 30 tick; tra 1 neu output giong file golden. */
static int run_fixture(const ranc_config *cfg, const char *name, profiler_t *p)
{
    char model[128], golden[128];
    ranc_grid g;
    ranc_model m;
    FILE *fp;
    int same;

    snprintf(model, sizeof(model), "fixtures/%s.json", name);
    snprintf(golden, sizeof(golden), "fixtures/golden/%s.out.txt", name);
    CHECK_EQ(ranc_config_validate(cfg), RANC_OK);
    CHECK_EQ(prof_init(p, 12), RANC_OK);
    CHECK_EQ(grid_init(&g, cfg, p), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, cfg, model), RANC_OK);
    fp = fopen(OUT_TMP, "wb");
    CHECK(fp != NULL);
    CHECK_EQ(sim_run_fp(&g, cfg, p, &m, 30, fp), RANC_OK);
    if (fp != NULL) {
        fclose(fp);
    }
    same = files_equal(OUT_TMP, golden);
    remove(OUT_TMP);
    model_free(&m);
    grid_free(&g);
    return same;
}

static uint64_t ceil_div(uint64_t a, uint64_t b)
{
    return (a + b - 1u) / b;
}

static void test_all_tiles_same_output(void)
{
    /* gom ca kich thuoc khong chia het va lon hon core */
    static const uint32_t tn[] = {1, 8, 32, 100, 1000};
    static const uint32_t ta[] = {0, 7, 32, 64, 5000};
    static const char *const names[] = {"rand_s1", "rand_s2", "rand_s3"};
    const uint64_t T = 30, C = 11, N = 256;
    ranc_config cfg;
    profiler_t base, p;
    size_t i, j, s;
    uint32_t v;

    for (s = 0; s < 3; s++) {
        ranc_config_default(&cfg);
        CHECK(run_fixture(&cfg, names[s], &base));
        for (i = 0; i < 5; i++) {
            for (j = 0; j < 5; j++) {
                for (v = 0; v < 4; v++) {
                    uint64_t groups, tiles;
                    ranc_config_default(&cfg);
                    cfg.tile_neurons = tn[i];
                    cfg.tile_axons = ta[j];
                    cfg.num_compute_units = 1u << i;
                    cfg.axon_scan = (v & 1u) ? RANC_AXON_SCAN_ACTIVE
                                             : RANC_AXON_SCAN_ALL;
                    cfg.writeback = (v & 2u) ? RANC_WRITEBACK_POTENTIAL
                                             : RANC_WRITEBACK_FULL_ROW;
                    CHECK(run_fixture(&cfg, names[s], &p));
                    CHECK_EQ(prof_total_count(&p, PROF_OP_ADD),
                             prof_total_count(&base, PROF_OP_ADD));
                    CHECK_EQ(prof_total_count(&p, PROF_PKT_HOP),
                             prof_total_count(&base, PROF_PKT_HOP));
                    groups = T * C * ceil_div(N, tn[i]);
                    tiles = ceil_div(256, ranc_config_tile_axons(&cfg));
                    CHECK_EQ(prof_total_calls(&p, PROF_CALL_STORE), groups);
                    if ((v & 1u) == 0) {
                        CHECK_EQ(prof_total_calls(&p, PROF_CALL_LOAD),
                                 groups * tiles);
                        CHECK_EQ(prof_total_bits(&p, PROF_SRAM_READ),
                                 prof_total_bits(&base, PROF_SRAM_READ));
                        CHECK_EQ(prof_total_bits(&p, PROF_OP_AND),
                                 prof_total_bits(&base, PROF_OP_AND));
                    } else {
                        CHECK(prof_total_bits(&p, PROF_SRAM_READ) <
                              prof_total_bits(&base, PROF_SRAM_READ));
                    }
                    CHECK_EQ(prof_total_calls(&p, PROF_CALL_LOAD),
                             prof_total_calls(&p, PROF_CALL_COMPUTE));
                    prof_free(&p);
                }
            }
        }
        prof_free(&base);
    }
}

static void test_config_keys(void)
{
    ranc_config cfg;
    ranc_config_default(&cfg);
    CHECK_EQ(cfg.num_compute_units, 1);
    CHECK_EQ(cfg.tile_neurons, 1);
    CHECK_EQ(ranc_config_tile_axons(&cfg), 256);
    CHECK_EQ(ranc_config_set_kv(&cfg, "tile_axons=16"), RANC_OK);
    CHECK_EQ(ranc_config_tile_axons(&cfg), 16);
    cfg.num_compute_units = 0;
    CHECK_EQ(ranc_config_validate(&cfg), RANC_ERR_RANGE);
    cfg.num_compute_units = 1;
    cfg.tile_neurons = 0;
    CHECK_EQ(ranc_config_validate(&cfg), RANC_ERR_RANGE);
}

int main(void)
{
    printf("test_tile_engine\n");
    RUN(test_config_keys);
    RUN(test_default_66050_cycles);
    RUN(test_tile_2x2_by_hand);
    RUN(test_active_skips_tiles);
    RUN(test_all_tiles_same_output);
    return TEST_RESULT();
}
