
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
#include "trace_writer.h"
#include "test_util.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define MNIST_IMAGES "data/mnist/t10k-images-idx3-ubyte"
#define MNIST_LABELS "data/mnist/t10k-labels-idx1-ubyte"

#define MODEL_PATH "fixtures/config1_model.json"
#define MNIST_TICKS 3u

#define TRACE_DIR "build/traces"
#define CORE_INPUTS_TRACE "build/traces/core_inputs.csv"
#define NEURON_SPIKES_TRACE "build/traces/neuron_spikes.csv"

/* =========================================================
 * TEST: ONE REAL MNIST IMAGE THROUGH FULL PIPELINE + TRACE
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

    trace_writer writer = {0};
    ranc_core_trace trace = {0};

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
    int trace_ready = 0;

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
     * 6. Initialize Trace Writer.
     * ----------------------------------------------------- */

    /* Tao thu muc trace (chay duoc tren ca Windows va Linux). */
    if (sim_make_dir(TRACE_DIR) != RANC_OK) {
        fprintf(stderr, "Cannot create trace directory\n");
        CHECK(0);
        goto cleanup;
    }

    rc = trace_writer_open(
        &writer,
        CORE_INPUTS_TRACE,
        NEURON_SPIKES_TRACE
    );

    CHECK_EQ(rc, 0);

    if (rc != 0) {
        goto cleanup;
    }

    trace_ready = 1;

    rc = trace_writer_bind(&writer, &trace);

    CHECK_EQ(rc, 0);

    if (rc != 0) {
        goto cleanup;
    }

    /* -----------------------------------------------------
     * 7. Run simulation with collector and trace.
     * ----------------------------------------------------- */

    rc = sim_run_fp_with_collector_and_trace(
        &grid,
        &cfg,
        &prof,
        &model,
        MNIST_TICKS,
        NULL,
        &collector,
        &trace
    );

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        goto cleanup;
    }

    CHECK_EQ(trace_writer_status(&writer), 0);

    /* -----------------------------------------------------
     * 8. Verify collected spike counts.
     * ----------------------------------------------------- */

    for (i = 0; i < collector.num_outputs; i++) {
        collected_sum += collector.spike_counts[i];
    }

    CHECK_EQ(collected_sum, collector.total_spikes);

    /* -----------------------------------------------------
     * 9. Run AdditivePooling and Prediction.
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

    CHECK(score_sum == (float)collected_sum);

    /* -----------------------------------------------------
     * 10. Print inference and trace result.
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

    printf("\nTRACE OUTPUT\n");
    printf("  Core inputs     : %s\n", CORE_INPUTS_TRACE);
    printf("  Neuron spikes   : %s\n", NEURON_SPIKES_TRACE);

    /*
     * Model weights are synthetic.
     * Prediction mismatch is NOT a test failure.
     */

cleanup:
    if (trace_ready) {
        CHECK_EQ(trace_writer_close(&writer), 0);
    }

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

    /* Bo MNIST khong nam trong repo (.gitignore): khong co thi bo qua,
     * giong tests/test_mnist.c. */
    {
        FILE *probe = fopen(MNIST_IMAGES, "rb");
        if (probe == NULL) {
            printf("  SKIP: khong thay %s\n", MNIST_IMAGES);
            return 0;
        }
        fclose(probe);
    }

    RUN(test_mnist_simulation_prediction);

    return TEST_RESULT();
}
