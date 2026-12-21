
#include "mnist.h"
#include "input_map.h"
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
#include <stdio.h>

/* MNIST test dataset. */
#define MNIST_IMAGES "data/mnist/t10k-images-idx3-ubyte"
#define MNIST_LABELS "data/mnist/t10k-labels-idx1-ubyte"

/* Synthetic Config 1 model generated before running this test. */
#define MODEL_PATH "fixtures/config1_model.json"

#define MNIST_TICKS 3u

/* =========================================================
 * TEST: ONE REAL MNIST IMAGE THROUGH THE FULL PIPELINE
 * ========================================================= */

static void test_mnist_simulation_prediction(void)
{
    Tensor *image = NULL;

    ranc_config cfg;
    ranc_grid grid = {0};
    ranc_model model = {0};
    ranc_model_meta meta = {0};
    profiler_t prof = {0};
    output_collector collector = {0};

    uint8_t pixels[MNIST_IMAGE_SIZE];

    float scores[10] = {0};

    uint32_t prediction = UINT32_MAX;

    int label = -1;
    int rc;

    uint64_t collected_sum = 0;
    float score_sum = 0.0f;

    size_t i;

    int prof_ready = 0;
    int grid_ready = 0;
    int model_ready = 0;
    int collector_ready = 0;

    const float *image_data;

    /* -----------------------------------------------------
     * 1. Load one real MNIST test image and its label.
     * ----------------------------------------------------- */

    rc = mnist_load_image(
        MNIST_IMAGES,
        MNIST_LABELS,
        0,
        &image,
        &label
    );

    CHECK_EQ(rc, MNIST_SUCCESS);

    if (rc != MNIST_SUCCESS) {
        goto cleanup;
    }

    CHECK(image != NULL);

    if (image == NULL) {
        goto cleanup;
    }

    CHECK_EQ(image->ndim, 2);
    CHECK_EQ(image->shape[0], 28);
    CHECK_EQ(image->shape[1], 28);
    CHECK_EQ(image->dtype, TENSOR_FLOAT32);

    CHECK(label >= 0 && label <= 9);

    if (image->ndim != 2 ||
        image->shape[0] != 28 ||
        image->shape[1] != 28 ||
        image->dtype != TENSOR_FLOAT32 ||
        label < 0 || label > 9) {
        goto cleanup;
    }

    /*
     * MNIST Loader returns normalized FLOAT32 [0,1].
     * Input Mapping expects raw uint8 pixels [0,255].
     * Reconstruct the original pixel values.
     */
    image_data = (const float *)image->data;

    for (i = 0; i < MNIST_IMAGE_SIZE; i++) {
        float value = image_data[i];
        float raw_value;

        CHECK(value >= 0.0f && value <= 1.0f);

        if (value < 0.0f || value > 1.0f) {
            goto cleanup;
        }

        raw_value = value * 255.0f + 0.5f;

        pixels[i] = (uint8_t)raw_value;
    }

    /* -----------------------------------------------------
     * 2. Initialize RANC configuration and profiler.
     * ----------------------------------------------------- */

    ranc_config_default(&cfg);

    rc = prof_init(
        &prof,
        cfg.num_cores_x * cfg.num_cores_y
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    prof_ready = 1;

    /* -----------------------------------------------------
     * 3. Initialize grid and load Config 1 model.
     * ----------------------------------------------------- */

    rc = grid_init(&grid, &cfg, &prof);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    grid_ready = 1;

    model_init(&model);
    model_ready = 1;

    rc = model_json_load(
        &model,
        &grid,
        &cfg,
        MODEL_PATH
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        fprintf(stderr, "model_json_load: %s\n", model.error);
        goto cleanup;
    }

    /* Config 1 has 250 output neurons. */
    CHECK_EQ(model.num_outputs, 250u);

    if (model.num_outputs != 250u) {
        goto cleanup;
    }

    /* -----------------------------------------------------
     * 4. Map MNIST image into input packets.
     * ----------------------------------------------------- */

    model_meta_config1(&meta);

    CHECK_EQ(meta.num_classes, 10u);
    CHECK_EQ(meta.pooling_step, 10u);
    CHECK_EQ(meta.num_slices, 4u);

    rc = input_map_image(
        &model,
        &meta,
        &cfg,
        pixels,
        MNIST_IMAGE_SIZE,
        0
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    CHECK(model_num_packets(&model) > 0);

    /* -----------------------------------------------------
     * 5. Initialize OutputCollector.
     * ----------------------------------------------------- */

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
        output_collector_reset(&collector, 0),
        RANC_OK
    );

    /* -----------------------------------------------------
     * 6. Run the actual simulator and collect output spikes.
     * ----------------------------------------------------- */

    rc = sim_run_fp_with_collector(
        &grid,
        &cfg,
        &prof,
        &model,
        MNIST_TICKS,
        NULL,
        &collector
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    /* -----------------------------------------------------
     * 7. Verify collected spike counts.
     * ----------------------------------------------------- */

    for (i = 0; i < collector.num_outputs; i++) {
        collected_sum += collector.spike_counts[i];
    }

    CHECK_EQ(collected_sum, collector.total_spikes);

    /* -----------------------------------------------------
     * 8. Run AdditivePooling and Prediction.
     * ----------------------------------------------------- */

    rc = prediction_from_output_collector(
        &collector,
        &meta,
        scores,
        &prediction
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    CHECK(prediction < 10u);

    if (prediction >= 10u) {
        goto cleanup;
    }

    for (i = 0; i < 10; i++) {
        CHECK(scores[i] >= 0.0f);
        score_sum += scores[i];
    }

    /* Every output neuron belongs to exactly one class. */
    CHECK(score_sum == (float)collected_sum);

    /* -----------------------------------------------------
     * 9. Print inference result.
     * ----------------------------------------------------- */

    printf("\nMNIST E2E RESULT\n");
    printf("  Image index     : 0\n");
    printf("  Ground-truth    : %d\n", label);
    printf("  Prediction      : %u\n", prediction);
    printf("  Collected spikes: %llu\n",
           (unsigned long long)collector.total_spikes);

    printf("  Class scores:\n");

    for (i = 0; i < 10; i++) {
        printf("    Class %u: %.2f\n",
               (unsigned)i,
               scores[i]);
    }

    printf("  Match           : %s\n",
           prediction == (uint32_t)label ? "YES" : "NO");

    /*
     * Model weights are synthetic.
     * Prediction mismatch is NOT a test failure.
     * This test verifies pipeline execution, not accuracy.
     */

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

    tensor_free(image);
}

/* =========================================================
 * MAIN
 * ========================================================= */

int main(void)
{
    printf("\n========== MNIST SIMULATION PREDICTION TEST ==========\n");

    RUN(test_mnist_simulation_prediction);

    return TEST_RESULT();
}

