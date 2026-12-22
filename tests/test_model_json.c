#include "csram_row.h"
#include "grid.h"
#include "model_json.h"
#include "ranc_status.h"
#include "test_util.h"

#include <stdlib.h>
#include <string.h>

#define TMP_JSON "build/test_model_tmp.json"

/* Doc dong 'row' cua core (x, y) da giai ma. */
static csram_row_t row_of(ranc_grid *g, const ranc_config *cfg, uint32_t x,
                          uint32_t y, uint32_t row)
{
    csram_row_t r;
    ranc_core *c = grid_core(g, x, y);
    csram_row_decode(cfg, core_sram_row_mut(&c->sram, row), &r);
    return r;
}

/* Ghi chuoi JSON ra file tam roi nap. */
static int load_text(ranc_model *m, ranc_grid *g, const ranc_config *cfg,
                     const char *text)
{
    FILE *fp = fopen(TMP_JSON, "w");
    if (fp == NULL) {
        return -100;
    }
    fputs(text, fp);
    fclose(fp);
    return model_json_load(m, g, cfg, TMP_JSON);
}

/* Mot core (0,0) co 1 neuron; %s chen vao cac truong neuron de lam hong. */
static const char *one_neuron(char *buf, size_t n, const char *neuron_fields)
{
    snprintf(buf, n,
             "{\"packets\": [], \"output_bus\": {\"coordinates\": [0, 2], \"num_outputs\": 2},"
             " \"cores\": [{\"coordinates\": [0, 0], \"axons\": [0], \"connections\": [[1]],"
             " \"neurons\": [{%s}]}]}",
             neuron_fields);
    return buf;
}

#define GOOD_FIELDS                                                         \
    "\"current_potential\": 0, \"reset_potential\": 0, \"weights\": [1],"   \
    " \"leak\": 0, \"positive_threshold\": 1, \"negative_threshold\": 0,"   \
    " \"reset_mode\": 0, \"destination_core_offset\": [0, 1],"              \
    " \"destination_axon\": 0, \"destination_tick\": 0"

/* Nap dung tung truong cua fixtures/two_core.json. */
static void test_load_two_core(void)
{
    ranc_config cfg;
    ranc_grid g;
    ranc_model m;
    csram_row_t r;
    ranc_core *c0, *c1, *ob;
    uint32_t i;

    ranc_config_default(&cfg);
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/two_core.json"), RANC_OK);
    CHECK_EQ(m.error[0], '\0');

    /* model */
    CHECK_EQ(m.num_cores, 2);
    CHECK_EQ(m.has_output_bus, 1);
    CHECK_EQ(m.out_x, 0);
    CHECK_EQ(m.out_y, 2);
    CHECK_EQ(m.num_outputs, 2);
    CHECK_EQ(m.num_ticks, 3);
    CHECK_EQ(model_num_packets(&m), 4);
    CHECK_EQ(m.ticks[0].len, 3);
    CHECK_EQ(m.ticks[1].len, 0);
    CHECK_EQ(m.ticks[2].len, 1);
    CHECK_EQ(m.ticks[0].items[2].axon, 3);
    CHECK_EQ(m.ticks[2].items[0].axon, 2);
    CHECK_EQ(m.ticks[2].items[0].tick, 1);
    CHECK_EQ(m.ticks[2].items[0].x, 0);
    CHECK_EQ(m.ticks[2].items[0].y, 0);

    /* core lop 1 o (0,0) */
    c0 = grid_core(&g, 0, 0);
    CHECK_EQ(c0->num_neurons_used, 2);
    CHECK_EQ(c0->axon_type[0], 0);
    CHECK_EQ(c0->axon_type[1], 1);
    CHECK_EQ(c0->axon_type[2], 0);
    CHECK_EQ(c0->axon_type[3], 1);
    CHECK_EQ(c0->axon_type[4], 0);   /* thieu -> 0 */
    CHECK_EQ(c0->axon_type[255], 0);

    r = row_of(&g, &cfg, 0, 0, 0);
    CHECK_EQ(bitvec_get(r.conn, 0), 1);
    CHECK_EQ(bitvec_get(r.conn, 1), 1);
    CHECK_EQ(bitvec_get(r.conn, 2), 0);
    CHECK_EQ(bitvec_get(r.conn, 3), 1);
    CHECK_EQ(bitvec_get(r.conn, 4), 0);
    CHECK_EQ(r.v, 0);
    CHECK_EQ(r.weights[0], 1);
    CHECK_EQ(r.weights[1], -1);
    CHECK_EQ(r.weights[2], 1);
    CHECK_EQ(r.weights[3], -1);
    CHECK_EQ(r.th_pos, 1);
    CHECK_EQ(r.th_neg, -5);
    CHECK_EQ(r.reset_mode, 0);
    CHECK_EQ(r.dx, 0);
    CHECK_EQ(r.dy, 1);
    CHECK_EQ(r.dst_axon, 0);
    CHECK_EQ(r.dst_tick, 0);

    r = row_of(&g, &cfg, 0, 0, 1);
    CHECK_EQ(bitvec_get(r.conn, 0), 0);
    CHECK_EQ(bitvec_get(r.conn, 1), 1);
    CHECK_EQ(bitvec_get(r.conn, 2), 0); /* hang ngan -> 0 */
    CHECK_EQ(bitvec_get(r.conn, 3), 0);
    CHECK_EQ(r.v, 5);
    CHECK_EQ(r.v_reset, 7);
    CHECK_EQ(r.leak, -1);
    CHECK_EQ(r.weights[0], 2);
    CHECK_EQ(r.weights[1], 0);          /* weights ngan -> 0 */
    CHECK_EQ(r.weights[3], 0);
    CHECK_EQ(r.th_pos, 3);
    CHECK_EQ(r.th_neg, -255);
    CHECK_EQ(r.reset_mode, 1);
    CHECK_EQ(r.dst_axon, 1);
    CHECK_EQ(r.dst_tick, 2);

    /* dong khong dung = mac dinh */
    for (i = 2; i < c0->sram.num_rows; i++) {
        r = row_of(&g, &cfg, 0, 0, i);
        if (r.th_pos != 1 || r.conn[0] != 0 || r.v != 0) {
            CHECK(0);
            break;
        }
    }

    /* core lop 2 o (0,1) gui ra output bus */
    c1 = grid_core(&g, 0, 1);
    CHECK_EQ(c1->num_neurons_used, 2);
    r = row_of(&g, &cfg, 0, 1, 1);
    CHECK_EQ(bitvec_get(r.conn, 1), 1);
    CHECK_EQ(r.dst_axon, 1);

    /* o output bus, core rong */
    ob = grid_core(&g, 0, 2);
    CHECK_EQ(ob->is_output_bus, 1);
    CHECK_EQ(ob->num_outputs, 2);
    CHECK_EQ(grid_core(&g, 3, 2)->num_neurons_used, 0);
    CHECK_EQ(row_of(&g, &cfg, 3, 2, 0).th_pos, 1);

    model_free(&m);
    grid_free(&g);
}

/* Nap model khong duoc lam tang bo dem nao. */
static void test_load_not_counted(void)
{
    ranc_config cfg;
    ranc_grid g;
    ranc_model m;
    profiler_t p;
    int ev;
    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&p, 12), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &p), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/two_core.json"), RANC_OK);
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        CHECK_EQ(prof_total_count(&p, (prof_ev)ev), 0);
        CHECK_EQ(prof_total_bits(&p, (prof_ev)ev), 0);
    }
    model_free(&m);
    grid_free(&g);
    prof_free(&p);
}

/* Chup lai toan bo CSRAM de so sanh. */
static uint64_t *snapshot(ranc_grid *g)
{
    uint32_t c, words = g->cores[0].sram.num_rows * g->cores[0].sram.row_words;
    uint64_t *buf = (uint64_t *)malloc((size_t)grid_num_cores(g) * words * sizeof(uint64_t));
    for (c = 0; buf != NULL && c < grid_num_cores(g); c++) {
        memcpy(buf + (size_t)c * words, g->cores[c].sram.data, words * sizeof(uint64_t));
    }
    return buf;
}

/* Loi -> ma am, luoi va model giu nguyen nhu truoc. */
static void test_errors_keep_state(void)
{
    ranc_config cfg;
    ranc_grid g;
    ranc_model m;
    uint64_t *before, *after;
    size_t bytes;
    char buf[1024];

    ranc_config_default(&cfg);
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/two_core.json"), RANC_OK);
    before = snapshot(&g);
    bytes = (size_t)grid_num_cores(&g) * g.cores[0].sram.num_rows *
            g.cores[0].sram.row_words * sizeof(uint64_t);

    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/bad_coords.json"), RANC_ERR_RANGE);
    CHECK(strstr(m.error, "ngoai luoi") != NULL);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/bad_range.json"), RANC_ERR_RANGE);
    CHECK(strstr(m.error, "9 bit") != NULL);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/khong_co.json"), RANC_ERR_IO);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "configs/default.json"), RANC_ERR_ARG);
    /* thieu khoa bat buoc */
    CHECK_EQ(load_text(&m, &g, &cfg, one_neuron(buf, sizeof(buf),
             "\"current_potential\": 0, \"weights\": [1]")), RANC_ERR_ARG);
    CHECK(strstr(m.error, "thieu khoa") != NULL);

    after = snapshot(&g);
    CHECK(before != NULL && after != NULL && memcmp(before, after, bytes) == 0);
    CHECK_EQ(m.num_cores, 2);                 /* model cu con nguyen */
    CHECK_EQ(model_num_packets(&m), 4);
    CHECK_EQ(grid_core(&g, 0, 2)->is_output_bus, 1);
    CHECK_EQ(grid_core(&g, 0, 0)->num_neurons_used, 2);
    free(before);
    free(after);
    model_free(&m);
    grid_free(&g);
}

/* Chieu [neuron][axon] vuot A x N. */
static void test_bad_dims(void)
{
    ranc_config cfg;
    ranc_grid g;
    ranc_model m;
    ranc_config_default(&cfg);
    cfg.num_axons = 4;                 /* hang connections 5 phan tu > A = 4 */
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/bad_dims.json"), RANC_ERR_RANGE);
    CHECK(strstr(m.error, "connections[0]") != NULL);
    grid_free(&g);

    ranc_config_default(&cfg);
    cfg.num_neurons = 1;               /* two_core co 2 neuron / core > N = 1 */
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/two_core.json"), RANC_ERR_RANGE);
    CHECK(strstr(m.error, "num_neurons") != NULL);
    grid_free(&g);
    model_free(&m);
}

/* SRAM chi chua 1 dong nhung core dung 2 neuron -> RANC_ERR_CAPACITY. */
static void test_sram_too_small(void)
{
    ranc_config cfg;
    ranc_grid g;
    ranc_model m;
    ranc_config_default(&cfg);
    cfg.sram_capacity_bytes = 46;      /* 1 dong 368 bit */
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/two_core.json"), RANC_ERR_CAPACITY);
    CHECK(strstr(m.error, "chi chua 1 dong") != NULL);
    grid_free(&g);

    ranc_config_default(&cfg);
    cfg.sram_capacity_bytes = 92;      /* 2 dong: vua du */
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/two_core.json"), RANC_OK);
    grid_free(&g);
    model_free(&m);
}

/* Cac truong hop loi khac, tao JSON ngay trong test. */
static void test_more_errors(void)
{
    ranc_config cfg;
    ranc_grid g;
    ranc_model m;
    char buf[1024];
    ranc_config_default(&cfg);
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    model_init(&m);

    /* neuron hop le -> OK */
    CHECK_EQ(load_text(&m, &g, &cfg, one_neuron(buf, sizeof(buf), GOOD_FIELDS)), RANC_OK);

    /* dich ngoai luoi: (0,0) + (-1,0) */
    CHECK_EQ(load_text(&m, &g, &cfg, one_neuron(buf, sizeof(buf),
             "\"current_potential\": 0, \"reset_potential\": 0, \"weights\": [1],"
             " \"leak\": 0, \"positive_threshold\": 1, \"negative_threshold\": 0,"
             " \"reset_mode\": 0, \"destination_core_offset\": [-1, 0],"
             " \"destination_axon\": 0, \"destination_tick\": 0")), RANC_ERR_RANGE);
    /* gui toi output bus (0,2) nhung cong 2 >= num_outputs = 2 */
    CHECK_EQ(load_text(&m, &g, &cfg, one_neuron(buf, sizeof(buf),
             "\"current_potential\": 0, \"reset_potential\": 0, \"weights\": [1],"
             " \"leak\": 0, \"positive_threshold\": 1, \"negative_threshold\": 0,"
             " \"reset_mode\": 0, \"destination_core_offset\": [0, 2],"
             " \"destination_axon\": 2, \"destination_tick\": 0")), RANC_ERR_RANGE);
    CHECK(strstr(m.error, "output bus") != NULL);
    /* destination_tick = 16 >= T */
    CHECK_EQ(load_text(&m, &g, &cfg, one_neuron(buf, sizeof(buf),
             "\"current_potential\": 0, \"reset_potential\": 0, \"weights\": [1],"
             " \"leak\": 0, \"positive_threshold\": 1, \"negative_threshold\": 0,"
             " \"reset_mode\": 0, \"destination_core_offset\": [0, 1],"
             " \"destination_axon\": 0, \"destination_tick\": 16")), RANC_ERR_RANGE);
    /* reset_mode = 2 */
    CHECK_EQ(load_text(&m, &g, &cfg, one_neuron(buf, sizeof(buf),
             "\"current_potential\": 0, \"reset_potential\": 0, \"weights\": [1],"
             " \"leak\": 0, \"positive_threshold\": 1, \"negative_threshold\": 0,"
             " \"reset_mode\": 2, \"destination_core_offset\": [0, 1],"
             " \"destination_axon\": 0, \"destination_tick\": 0")), RANC_ERR_RANGE);
    /* nguong vuot 9 bit */
    CHECK_EQ(load_text(&m, &g, &cfg, one_neuron(buf, sizeof(buf),
             "\"current_potential\": 0, \"reset_potential\": 0, \"weights\": [1],"
             " \"leak\": 0, \"positive_threshold\": 300, \"negative_threshold\": 0,"
             " \"reset_mode\": 0, \"destination_core_offset\": [0, 1],"
             " \"destination_axon\": 0, \"destination_tick\": 0")), RANC_ERR_RANGE);
    /* so khong nguyen */
    CHECK_EQ(load_text(&m, &g, &cfg, one_neuron(buf, sizeof(buf),
             "\"current_potential\": 0.5, \"reset_potential\": 0, \"weights\": [1],"
             " \"leak\": 0, \"positive_threshold\": 1, \"negative_threshold\": 0,"
             " \"reset_mode\": 0, \"destination_core_offset\": [0, 1],"
             " \"destination_axon\": 0, \"destination_tick\": 0")), RANC_ERR_ARG);

    /* core trung o output bus / trung toa do / loai axon >= W / connection = 2 */
    CHECK_EQ(load_text(&m, &g, &cfg,
             "{\"packets\": [], \"output_bus\": {\"coordinates\": [0, 2], \"num_outputs\": 2},"
             " \"cores\": [{\"coordinates\": [0, 2], \"axons\": [], \"connections\": [], \"neurons\": []}]}"),
             RANC_ERR_ARG);
    CHECK_EQ(load_text(&m, &g, &cfg,
             "{\"packets\": [], \"output_bus\": {\"coordinates\": [0, 2], \"num_outputs\": 2},"
             " \"cores\": [{\"coordinates\": [1, 1], \"axons\": [], \"connections\": [], \"neurons\": []},"
             "             {\"coordinates\": [1, 1], \"axons\": [], \"connections\": [], \"neurons\": []}]}"),
             RANC_ERR_ARG);
    CHECK_EQ(load_text(&m, &g, &cfg,
             "{\"packets\": [], \"output_bus\": {\"coordinates\": [0, 2], \"num_outputs\": 2},"
             " \"cores\": [{\"coordinates\": [1, 1], \"axons\": [4], \"connections\": [], \"neurons\": []}]}"),
             RANC_ERR_RANGE);
    CHECK_EQ(load_text(&m, &g, &cfg,
             "{\"packets\": [], \"output_bus\": {\"coordinates\": [0, 2], \"num_outputs\": 2},"
             " \"cores\": [{\"coordinates\": [1, 1], \"axons\": [], \"connections\": [[2]], \"neurons\": []}]}"),
             RANC_ERR_RANGE);
    /* output bus: thieu / ngoai luoi / num_outputs > 256 */
    CHECK_EQ(load_text(&m, &g, &cfg, "{\"packets\": [], \"cores\": []}"), RANC_ERR_ARG);
    CHECK_EQ(load_text(&m, &g, &cfg,
             "{\"packets\": [], \"output_bus\": {\"coordinates\": [0, 3], \"num_outputs\": 2}, \"cores\": []}"),
             RANC_ERR_RANGE);
    CHECK_EQ(load_text(&m, &g, &cfg,
             "{\"packets\": [], \"output_bus\": {\"coordinates\": [0, 2], \"num_outputs\": 257}, \"cores\": []}"),
             RANC_ERR_RANGE);
    /* packet: core ngoai luoi / axon >= A / tick >= T */
    CHECK_EQ(load_text(&m, &g, &cfg,
             "{\"packets\": [[{\"destination_core\": [-1, 0], \"destination_axon\": 0, \"destination_tick\": 0}]],"
             " \"output_bus\": {\"coordinates\": [0, 2], \"num_outputs\": 2}, \"cores\": []}"),
             RANC_ERR_RANGE);
    CHECK_EQ(load_text(&m, &g, &cfg,
             "{\"packets\": [[{\"destination_core\": [0, 0], \"destination_axon\": 256, \"destination_tick\": 0}]],"
             " \"output_bus\": {\"coordinates\": [0, 2], \"num_outputs\": 2}, \"cores\": []}"),
             RANC_ERR_RANGE);
    CHECK_EQ(load_text(&m, &g, &cfg,
             "{\"packets\": [[{\"destination_core\": [0, 0], \"destination_axon\": 0, \"destination_tick\": 16}]],"
             " \"output_bus\": {\"coordinates\": [0, 2], \"num_outputs\": 2}, \"cores\": []}"),
             RANC_ERR_RANGE);
    /* model cu (1 core, 0 packet) van con */
    CHECK_EQ(m.num_cores, 1);
    CHECK_EQ(grid_core(&g, 0, 0)->num_neurons_used, 1);

    model_free(&m);
    grid_free(&g);
    remove(TMP_JSON);
}

/* Nap lai model khac: core cu bi xoa ve rong. */
static void test_reload_resets(void)
{
    ranc_config cfg;
    ranc_grid g;
    ranc_model m;
    char buf[1024];
    ranc_config_default(&cfg);
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/two_core.json"), RANC_OK);
    CHECK_EQ(load_text(&m, &g, &cfg, one_neuron(buf, sizeof(buf), GOOD_FIELDS)), RANC_OK);
    CHECK_EQ(grid_core(&g, 0, 0)->num_neurons_used, 1);
    CHECK_EQ(grid_core(&g, 0, 1)->num_neurons_used, 0);       /* core (0,1) da xoa */
    CHECK_EQ(row_of(&g, &cfg, 0, 1, 0).th_pos, 1);
    CHECK_EQ(row_of(&g, &cfg, 0, 0, 1).th_pos, 1);            /* dong 1 ve mac dinh */
    CHECK_EQ(grid_core(&g, 0, 0)->axon_type[1], 0);
    model_free(&m);
    grid_free(&g);
    remove(TMP_JSON);
}

static void test_add_packet(void)
{
    ranc_model m;
    ranc_in_packet p = {1, 0, 7, 0};
    model_init(&m);
    CHECK_EQ(model_add_packet(&m, 5, &p), RANC_OK);
    CHECK_EQ(m.num_ticks, 6);
    CHECK_EQ(m.ticks[5].len, 1);
    CHECK_EQ(m.ticks[5].items[0].axon, 7);
    CHECK_EQ(model_add_packet(&m, 2, &p), RANC_OK);
    CHECK_EQ(m.num_ticks, 6);
    CHECK_EQ(model_num_packets(&m), 2);
    CHECK_EQ(model_add_packet(NULL, 0, &p), RANC_ERR_ARG);
    CHECK_EQ(model_add_packet(&m, 0, NULL), RANC_ERR_ARG);
    model_free(&m);
    CHECK_EQ(m.num_ticks, 0);
}

static void test_meta(void)
{
    ranc_model_meta meta, before;
    memset(&meta, 0, sizeof(meta));
    CHECK_EQ(model_meta_load(&meta, "fixtures/model_meta.json"), RANC_OK);
    CHECK_EQ(meta.num_slices, 4);
    CHECK_EQ(meta.slice_start[0], 0);
    CHECK_EQ(meta.slice_end[0], 256);
    CHECK_EQ(meta.slice_start[1], 176);
    CHECK_EQ(meta.slice_end[1], 432);
    CHECK_EQ(meta.slice_start[3], 528);
    CHECK_EQ(meta.slice_end[3], 784);
    CHECK_EQ(meta.num_classes, 10);
    CHECK_EQ(meta.pooling_step, 10);

    before = meta;
    CHECK_EQ(model_meta_load(&meta, "fixtures/khong_co.json"), RANC_ERR_IO);
    CHECK_EQ(model_meta_load(&meta, "fixtures/two_core.json"), RANC_ERR_ARG);
    CHECK(memcmp(&meta, &before, sizeof(meta)) == 0);
}

/* Bo packet co san (dung khi --mnist thay bang anh khac) roi them lai duoc. */
static void test_clear_packets(void)
{
    ranc_config cfg;
    ranc_grid g;
    ranc_model m;
    ranc_in_packet pk = {0, 0, 1, 0};

    ranc_config_default(&cfg);
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    model_init(&m);
    CHECK_EQ(model_json_load(&m, &g, &cfg, "fixtures/two_core.json"), RANC_OK);
    CHECK_EQ(model_num_packets(&m), 4);
    model_clear_packets(&m);
    CHECK_EQ(model_num_packets(&m), 0);
    CHECK_EQ(m.num_ticks, 0);
    CHECK_EQ(m.num_outputs, 2);
    CHECK_EQ(model_add_packet(&m, 1, &pk), RANC_OK);
    CHECK_EQ(model_num_packets(&m), 1);
    model_clear_packets(NULL);
    model_free(&m);
    grid_free(&g);
}

int main(void)
{
    printf("test_model_json\n");
    RUN(test_load_two_core);
    RUN(test_load_not_counted);
    RUN(test_errors_keep_state);
    RUN(test_bad_dims);
    RUN(test_sram_too_small);
    RUN(test_more_errors);
    RUN(test_reload_resets);
    RUN(test_add_packet);
    RUN(test_clear_packets);
    RUN(test_meta);
    return TEST_RESULT();
}
