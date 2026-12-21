#include "sim.h"
#include "prediction.h"
#include "output_collector.h"
#include "model_json.h"
#include "grid.h"
#include "ranc_config.h"
#include "profiler.h"
#include "ranc_status.h"
#include "test_util.h"

#include <stdint.h>
#include <stddef.h>

/* =========================================================
 * TEST: SIMULATION -> OUTPUT COLLECTOR -> PREDICTION
 * ========================================================= */

static void test_sim_collector_prediction(void)
{
    ranc_config cfg;
    ranc_grid grid = {0};
    ranc_model model = {0};
    profiler_t prof = {0};
    output_collector collector = {0};
    ranc_model_meta meta = {0};

    float scores[4] = {0};
    uint32_t prediction = UINT32_MAX;

    uint64_t sum = 0;
    size_t i;

    int rc;
    int prof_ready = 0;
    int grid_ready = 0;
    int model_ready = 0;
    int collector_ready = 0;

    /* 1. Initialize configuration. */
    ranc_config_default(&cfg);

    /* 2. Initialize profiler. */
    rc = prof_init(
        &prof,
        cfg.num_cores_x * cfg.num_cores_y
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    prof_ready = 1;

    /* 3. Initialize grid. */
    rc = grid_init(&grid, &cfg, &prof);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    grid_ready = 1;

    /* 4. Load simulation model. */
    model_init(&model);
    model_ready = 1;

    rc = model_json_load(
        &model,
        &grid,
        &cfg,
        "fixtures/rand_s1.json"
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    /* 5. Validate output dimension. */
   /* rand_s1 fixture co 8 output neurons. */
CHECK_EQ(model.num_outputs, 8u);

if (model.num_outputs != 8u) {
    goto cleanup;
}

    /* 6. Initialize OutputCollector. */
    rc = output_collector_init(
        &collector,
        model.num_outputs
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    collector_ready = 1;

    CHECK_EQ(
        output_collector_reset(&collector, 1),
        RANC_OK
    );

/* Test tong quat: 4 classes, moi class gom 2 outputs. */
meta.num_classes = 4;
meta.pooling_step = 4;

    /* 8. Run simulator and collect output spikes. */
    rc = sim_run_fp_with_collector(
        &grid,
        &cfg,
        &prof,
        &model,
        30,
        NULL,
        &collector
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    /* 9. Verify collected spike count. */
    for (i = 0; i < collector.num_outputs; i++) {
        sum += collector.spike_counts[i];
    }

    CHECK(sum == collector.total_spikes);

    /* 10. Run prediction. */
    rc = prediction_from_output_collector(
        &collector,
        &meta,
        scores,
        &prediction
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc == RANC_OK) {
        CHECK(prediction < meta.num_classes);

        for (i = 0; i < meta.num_classes; i++) {
            CHECK(scores[i] >= 0.0f);
        }
    }

cleanup:
    if (collector_ready) {
        output_collector_free(&collector);
    }

    if (model_ready) {
        model_free(&model);
    }

    if (grid_ready) {
        grid_free(&grid);
    }

    if (prof_ready) {
        prof_free(&prof);
    }
}

int main(void)
{
    printf("\n========== SIMULATION PREDICTION TEST ==========\n");

    RUN(test_sim_collector_prediction);

    return TEST_RESULT();
}