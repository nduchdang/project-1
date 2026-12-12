#include "core_controller.h"
#include "csram_row.h"
#include "grid.h"
#include "model_json.h"
#include "neuron_block.h"
#include "noc.h"
#include "output_bus.h"
#include "ranc_status.h"
#include "sim.h"
#include "test_util.h"

#include <string.h>

#define BUS_TXT "build/test_bus.txt"

static void test_indexing(void)
{
    ranc_config cfg;
    ranc_grid g;
    uint32_t x, y;
    ranc_config_default(&cfg);
    cfg.num_cores_x = 3;
    cfg.num_cores_y = 2;
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    CHECK_EQ(grid_num_cores(&g), 6);
    for (y = 0; y < 2; y++) {
        for (x = 0; x < 3; x++) {
            ranc_core *c = grid_core(&g, x, y);
            CHECK_EQ(grid_index(&g, x, y), x + y * 3);
            CHECK(c != NULL);
            if (c != NULL) {
                CHECK_EQ(c->id, x + y * 3);
                CHECK_EQ(c->x, x);
                CHECK_EQ(c->y, y);
                CHECK_EQ(c->sram.core_id, c->id);
                CHECK_EQ(c->sched.core_id, c->id);
                CHECK_EQ(c->sched.curr, 15);
            }
        }
    }
    CHECK_EQ(grid_index(&g, 2, 1), 5);
    CHECK_EQ(grid_index(&g, 3, 0), RANC_ERR_RANGE);
    CHECK_EQ(grid_index(&g, 0, 2), RANC_ERR_RANGE);
    CHECK_EQ(grid_index(NULL, 0, 0), RANC_ERR_ARG);
    CHECK(grid_core(&g, 3, 0) == NULL);
    grid_free(&g);
}

/* Luoi mac dinh 4x3 (MNIST config 1): lop 1 o (j,0), lop 2 o (0,1),
 * output bus o (0,2). */
static void test_default_grid_mnist(void)
{
    ranc_config cfg;
    ranc_grid g;
    ranc_config_default(&cfg);
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    CHECK_EQ(g.nx, 4);
    CHECK_EQ(g.ny, 3);
    CHECK_EQ(grid_num_cores(&g), 12);
    CHECK_EQ(grid_index(&g, 3, 0), 3);
    CHECK_EQ(grid_index(&g, 0, 1), 4);
    CHECK_EQ(grid_index(&g, 0, 2), 8);
    CHECK_EQ(grid_index(&g, 3, 2), 11);
    CHECK_EQ(g.cores[11].sram.num_rows, 256);
    grid_free(&g);
}

/* Core rong: moi dong = dong mac dinh (th_pos = 1), khoi tao khong dem. */
static void test_default_rows(void)
{
    ranc_config cfg;
    ranc_grid g;
    profiler_t p;
    csram_row_t r;
    uint32_t c, row;
    int ok = 1, ev;
    ranc_config_default(&cfg);
    CHECK_EQ(prof_init(&p, 12), RANC_OK);
    CHECK_EQ(grid_init(&g, &cfg, &p), RANC_OK);
    for (c = 0; c < grid_num_cores(&g); c++) {
        ranc_core *core = &g.cores[c];
        CHECK_EQ(core->num_axons, 256);
        CHECK_EQ(core->num_neurons_used, 0);
        CHECK_EQ(core->is_output_bus, 0);
        for (row = 0; row < core->sram.num_rows; row++) {
            csram_row_decode(&cfg, core_sram_row_mut(&core->sram, row), &r);
            if (r.th_pos != 1 || r.v != 0 || r.conn[0] != 0) {
                ok = 0;
            }
        }
    }
    CHECK(ok);
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        CHECK_EQ(prof_total_count(&p, (prof_ev)ev), 0);
    }
    grid_free(&g);
    prof_free(&p);
}

static void test_grid_errors(void)
{
    ranc_config cfg;
    ranc_grid g;
    ranc_config_default(&cfg);
    cfg.sram_capacity_bytes = 8; /* khong vua dong nao */
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_ERR_CAPACITY);
    CHECK(g.cores == NULL);
    grid_free(&g); /* an toan khi goi lai */
    ranc_config_default(&cfg);
    cfg.num_cores_y = 0;
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_ERR_RANGE);
}

static void test_output_bus(void)
{
    output_bus b;
    FILE *fp;
    char line[128];

    output_bus_init(&b);
    fp = fopen(BUS_TXT, "w");
    CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    CHECK_EQ(output_bus_push(&b, 5), RANC_OK);
    CHECK_EQ(output_bus_push(&b, 17), RANC_OK);
    CHECK_EQ(output_bus_count(&b), 2);
    CHECK_EQ(output_bus_flush(&b, 3, fp), RANC_OK);
    CHECK_EQ(output_bus_count(&b), 0);
    CHECK_EQ(output_bus_flush(&b, 4, fp), RANC_OK); /* tick khong co spike */
    fclose(fp);

    fp = fopen(BUS_TXT, "r");
    CHECK(fp != NULL);
    if (fp != NULL) {
        CHECK(fgets(line, sizeof(line), fp) != NULL);
        CHECK(strcmp(line, "3: 5 17\n") == 0);
        CHECK(fgets(line, sizeof(line), fp) != NULL);
        CHECK(strcmp(line, "4:\n") == 0);
        fclose(fp);
    }
    output_bus_free(&b);
    remove(BUS_TXT);
}

/* Moi ham chua lam phai link duoc va bao RANC_ERR_NOT_IMPLEMENTED.
 * Khi lam that mot ham: xoa dong tuong ung o day, viet tests/test_<module>.c. */
static void stubs_link_and_report(void)
{
    ranc_config cfg;
    ranc_grid g;
    output_bus bus;
    ranc_packet pkt = {-3, 1, 0, 0};
    uint64_t axons[4] = {0};
    csram_row_t row;
    uint8_t types[4] = {0};
    bool fired = false;

    ranc_config_default(&cfg);
    CHECK_EQ(grid_init(&g, &cfg, NULL), RANC_OK);
    output_bus_init(&bus);

    csram_row_default(&row);
    CHECK_EQ(neuron_block_run(&cfg, &row, axons, types, NULL, 0, &fired),
             RANC_ERR_NOT_IMPLEMENTED);
    CHECK_EQ(core_controller_tick(&g, &g.cores[0], &cfg, 1, &bus),
             RANC_ERR_NOT_IMPLEMENTED);
    CHECK_EQ(noc_send(&g, 3, &pkt), RANC_ERR_NOT_IMPLEMENTED);
    CHECK_EQ(sim_run(&g, &cfg, NULL, 4, "build/out"),
             RANC_ERR_NOT_IMPLEMENTED);
    CHECK(strcmp(ranc_status_str(RANC_ERR_NOT_IMPLEMENTED),
                 "not implemented") == 0);

    output_bus_free(&bus);
    grid_free(&g);
}

int main(void)
{
    printf("test_grid\n");
    RUN(test_indexing);
    RUN(test_default_grid_mnist);
    RUN(test_default_rows);
    RUN(test_grid_errors);
    RUN(test_output_bus);
    RUN(stubs_link_and_report);
    return TEST_RESULT();
}
