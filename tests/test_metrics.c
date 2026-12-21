/* Kiem chung so dem (T32/T39): voi nhieu cau hinh, so dem cua profiler phai
 * khop cong thuc tinh tay (xem docs/kiem_chung.md muc 2):
 *   SRAM_READ  = ticks * C * R,  bits = count * row_bits
 *   SRAM_WRITE = ticks * C * R,  bits = count * row_bits (full_row)
 *                                 hoac count * bits     (potential)
 *   OP_AND     = ticks * C * R,  bits = count * A
 *   OP_ADD bits = count * bits;  OP_ADD >= ticks * C * R (leak)
 *   SCHED_READ = SCHED_CLEAR = ticks * C, bits = count * A
 *   PKT_SEND = PKT_DELIVER, moi packet/hop = noc_packet_bits
 * va tong events.csv = tong profiler.
 * Them 1 mang hinh dang config 1 (4 core lop 1 -> 1 core lop 2 -> output bus)
 * dung tay de kiem tra so hop: core (j,0) -> (0,1) di j+1 hop. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bitvec.h"
#include "core_sram.h"
#include "csram_row.h"
#include "grid.h"
#include "model_json.h"
#include "noc.h"
#include "profiler.h"
#include "ranc_config.h"
#include "ranc_status.h"
#include "sim.h"
#include "test_util.h"

#define EVENTS "build/test_metrics_events.csv"

typedef struct {
    const char *key[4];
    const char *val[4];
} variant;

/* Tong count/bits tung su kien doc lai tu events.csv. */
static void sum_events(uint64_t *cnt, uint64_t *bits)
{
    FILE *fp = fopen(EVENTS, "r");
    char line[256];
    int ev;
    memset(cnt, 0, sizeof(uint64_t) * PROF_NUM_EVENTS);
    memset(bits, 0, sizeof(uint64_t) * PROF_NUM_EVENTS);
    while (fp != NULL && fgets(line, sizeof(line), fp) != NULL) {
        unsigned long long t, c, n, b;
        char name[32];
        if (sscanf(line, "%llu,%llu,%31[^,],%llu,%llu", &t, &c, name, &n, &b) != 5) {
            continue;
        }
        for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
            if (strcmp(name, prof_ev_name((prof_ev)ev)) == 0) {
                cnt[ev] += n;
                bits[ev] += b;
            }
        }
    }
    if (fp != NULL) {
        fclose(fp);
    }
}

static void check_variant(const variant *v)
{
    ranc_config cfg;
    profiler_t p;
    ranc_grid g;
    ranc_model m;
    uint64_t cnt[PROF_NUM_EVENTS], bits[PROF_NUM_EVENTS];
    const uint64_t ticks = 6, C = 11; /* 12 o, 1 la output bus */
    uint64_t R, reads;
    uint32_t pb;
    int i, ev;

    ranc_config_default(&cfg);
    for (i = 0; i < 4 && v->key[i] != NULL; i++) {
        CHECK_EQ(ranc_config_set(&cfg, v->key[i], v->val[i]), RANC_OK);
    }
    /* SRAM vua du N dong */
    cfg.sram_capacity_bytes = (cfg.num_neurons * csram_row_bits(&cfg) + 7u) / 8u;
    CHECK_EQ(ranc_config_validate(&cfg), RANC_OK);
    CHECK_EQ(prof_init(&p, 12), RANC_OK);
    CHECK_EQ(prof_open_events(&p, EVENTS), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &p), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/rand_s1.json"), RANC_OK);
    CHECK_EQ(sim_run_fp(&g, &cfg, &p, &m, ticks, NULL), RANC_OK);
    fflush(p.events_fp);

    /* rand_s1: 4 core x 16 neuron dung; used -> chi 4 core co dong */
    if (cfg.row_scan == RANC_ROW_SCAN_USED) {
        reads = ticks * 4u * 16u;
        R = 16;
    } else {
        R = cfg.num_neurons;
        reads = ticks * C * R;
    }
    (void)R;
    pb = noc_packet_bits(&cfg);

    CHECK_EQ(prof_total_count(&p, PROF_SRAM_READ), reads);
    CHECK_EQ(prof_total_bits(&p, PROF_SRAM_READ), reads * csram_row_bits(&cfg));
    CHECK_EQ(prof_total_count(&p, PROF_SRAM_WRITE), reads);
    CHECK_EQ(prof_total_bits(&p, PROF_SRAM_WRITE),
             reads * (cfg.writeback == RANC_WRITEBACK_POTENTIAL
                          ? cfg.bits : csram_row_bits(&cfg)));
    CHECK_EQ(prof_total_count(&p, PROF_OP_AND), reads);
    CHECK_EQ(prof_total_bits(&p, PROF_OP_AND), reads * cfg.num_axons);
    CHECK_EQ(prof_total_bits(&p, PROF_OP_ADD),
             prof_total_count(&p, PROF_OP_ADD) * cfg.bits);
    CHECK(prof_total_count(&p, PROF_OP_ADD) >= reads);
    CHECK_EQ(prof_total_count(&p, PROF_SCHED_READ), ticks * C);
    CHECK_EQ(prof_total_count(&p, PROF_SCHED_CLEAR), ticks * C);
    CHECK_EQ(prof_total_bits(&p, PROF_SCHED_READ), ticks * C * cfg.num_axons);
    CHECK_EQ(prof_total_bits(&p, PROF_SCHED_WRITE),
             prof_total_count(&p, PROF_SCHED_WRITE));
    CHECK_EQ(prof_total_count(&p, PROF_PKT_SEND),
             prof_total_count(&p, PROF_PKT_DELIVER));
    CHECK_EQ(prof_total_bits(&p, PROF_PKT_SEND),
             prof_total_count(&p, PROF_PKT_SEND) * pb);
    CHECK_EQ(prof_total_bits(&p, PROF_PKT_HOP),
             prof_total_count(&p, PROF_PKT_HOP) * pb);
    CHECK(prof_total_count(&p, PROF_SCHED_WRITE) <=
          prof_total_count(&p, PROF_PKT_DELIVER));

    sum_events(cnt, bits);
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        CHECK_EQ(cnt[ev], prof_total_count(&p, (prof_ev)ev));
        CHECK_EQ(bits[ev], prof_total_bits(&p, (prof_ev)ev));
    }
    model_free(&m);
    grid_free(&g);
    prof_free(&p);
    remove(EVENTS);
}

static void test_formula_variants(void)
{
    static const variant vs[] = {
        {{NULL}, {NULL}},
        {{"num_axons", NULL}, {"64", NULL}},
        {{"num_axons", NULL}, {"1024", NULL}},
        {{"num_neurons", NULL}, {"64", NULL}},
        {{"num_neurons", NULL}, {"700", NULL}},
        {{"bits", NULL}, {"14", NULL}},
        {{"writeback", NULL}, {"potential", NULL}},
        {{"row_scan", NULL}, {"used", NULL}},
        {{"row_scan", "writeback", "bits", NULL}, {"used", "potential", "12", NULL}},
        {{"max_tick_offset", NULL}, {"32", NULL}},
    };
    size_t i;
    for (i = 0; i < sizeof(vs) / sizeof(vs[0]); i++) {
        int before = test_failures;
        check_variant(&vs[i]);
        if (test_failures != before) {
            fprintf(stderr, "  (bien the %u: %s=%s)\n", (unsigned)i,
                    vs[i].key[0] ? vs[i].key[0] : "mac dinh",
                    vs[i].val[0] ? vs[i].val[0] : "");
        }
    }
}

/* ---- mang hinh dang config 1, dung tay ----
 * Lop 1: core (j,0), j = 0..3, neuron i noi axon i, nguong 1, gui toi
 *        (0,1) axon 64j + i (offset (-j, +1) -> j+1 hop).
 * Lop 2: core (0,1), neuron i noi axon i, gui toi output bus (0,2) cong i
 *        (1 hop).
 * Bom 1 spike vao axon i cua core (j,0) (tu router (0,0): j hop).
 * Moi spike dau vao lam dung 1 neuron lop 1 ban, roi 1 neuron lop 2 ban. */
static void put(ranc_core *c, const ranc_config *cfg, uint32_t row,
                uint32_t axon, int32_t dx, int32_t dy, uint32_t dst)
{
    csram_row_t r;
    csram_row_default(&r);
    bitvec_set(r.conn, axon, 1);
    r.weights[0] = 1;
    r.th_pos = 1;
    r.th_neg = -5;
    r.dx = dx;
    r.dy = dy;
    r.dst_axon = dst;
    CHECK_EQ(csram_row_encode(cfg, &r, core_sram_row_mut(&c->sram, row)), RANC_OK);
}

static void test_config1_hops_by_hand(void)
{
    ranc_config cfg;
    profiler_t p;
    ranc_grid g;
    ranc_model m;
    uint32_t j, i;
    /* spike vao: core j nhan k_j packet (axon 0..k_j-1) o tick 0 */
    const uint32_t k[4] = {3, 1, 4, 2};
    uint64_t in = 0, hops = 0, l1 = 0;

    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&p, 12), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &p), RANC_OK);
    model_init(&m);
    for (j = 0; j < 4; j++) {
        ranc_core *c = grid_core(&g, j, 0);
        for (i = 0; i < 64; i++) {
            put(c, &cfg, i, i, -(int32_t)j, 1, 64u * j + i);
        }
        c->num_neurons_used = 64;
        for (i = 0; i < k[j]; i++) {
            ranc_in_packet pk;
            pk.x = j;
            pk.y = 0;
            pk.axon = i;
            pk.tick = 0;
            CHECK_EQ(model_add_packet(&m, 0, &pk), RANC_OK);
            in++;
            hops += j;          /* (0,0) -> (j,0) */
            hops += j + 1u;     /* (j,0) -> (0,1) */
            hops += 1u;         /* (0,1) -> (0,2) */
            l1++;
        }
    }
    for (i = 0; i < 250; i++) {
        put(grid_core(&g, 0, 1), &cfg, i, i, 0, 1, i);
    }
    grid_core(&g, 0, 1)->num_neurons_used = 250;
    grid_core(&g, 0, 2)->is_output_bus = 1;
    grid_core(&g, 0, 2)->num_outputs = 250;

    CHECK_EQ(sim_run_fp(&g, &cfg, &p, &m, 4, NULL), RANC_OK);
    /* packet = dau vao + lop 1 ban + lop 2 ban */
    CHECK_EQ(prof_total_count(&p, PROF_PKT_SEND), in + l1 + l1);
    CHECK_EQ(prof_total_count(&p, PROF_PKT_HOP), hops);
    CHECK_EQ(prof_total_count(&p, PROF_PKT_DELIVER), in + 2u * l1);
    /* 2 lop: SCHED_WRITE = spike vao lop 1 + spike vao lop 2 */
    CHECK_EQ(prof_total_count(&p, PROF_SCHED_WRITE), in + l1);
    /* output bus nhan l1 spike: DELIVER tren o (0,2) = l1 */
    CHECK_EQ(prof_count(&p, 8, PROF_PKT_DELIVER), l1);

    model_free(&m);
    grid_free(&g);
    prof_free(&p);
}

int main(void)
{
    printf("test_metrics\n");
    RUN(test_formula_variants);
    RUN(test_config1_hops_by_hand);
    return TEST_RESULT();
}
