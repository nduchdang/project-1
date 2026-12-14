
#include <stdio.h>
#include <stdint.h>

#include "tensor.h"
#include "tea_layer.h"
#include "compute.h"
#include "compute_wrapper.h"
#include "test_util.h"

/* =========================================
 * 1. Helper Functions
 * ========================================= */

/*
 * Tao Tensor 2 chieu FLOAT32.
 */
static Tensor *create_tensor_2d(
    int rows,
    int cols,
    const float *values)
{
    int shape[2] = {rows, cols};

    Tensor *tensor = tensor_create(
        2,
        shape,
        TENSOR_FLOAT32
    );

    if (tensor == NULL) {
        return NULL;
    }

    float *data = (float *)tensor->data;

    for (size_t i = 0; i < tensor->num_elements; i++) {
        data[i] = values[i];
    }

    return tensor;
}


/*
 * Tao Tensor 1 chieu FLOAT32.
 */
static Tensor *create_tensor_1d(
    int size,
    const float *values)
{
    int shape[1] = {size};

    Tensor *tensor = tensor_create(
        1,
        shape,
        TENSOR_FLOAT32
    );

    if (tensor == NULL) {
        return NULL;
    }

    float *data = (float *)tensor->data;

    for (size_t i = 0; i < tensor->num_elements; i++) {
        data[i] = values[i];
    }

    return tensor;
}


/*
 * So sanh FLOAT32.
 */
static int float_equal(float a, float b)
{
    float diff = a - b;

    if (diff < 0.0f) {
        diff = -diff;
    }

    return diff < 0.0001f;
}


/*
 * Tao TeaLayer dung cho cac test.
 *
 * Weights shape: [input_size, output_size]
 * Bias shape:    [output_size]
 */
static TeaLayer *create_test_layer(int use_bias)
{
    const float weight_values[] = {
        -2.0f, 1.0f,
         3.0f, 4.0f
    };

    const float bias_values[] = {
         1.0f, -2.0f
    };

    Tensor *weights = create_tensor_2d(
        2,
        2,
        weight_values
    );

    Tensor *bias = NULL;

    if (use_bias) {
        bias = create_tensor_1d(
            2,
            bias_values
        );
    }

    if (weights == NULL ||
        (use_bias && bias == NULL)) {

        tensor_free(weights);
        tensor_free(bias);

        return NULL;
    }

    TeaLayerConfig config;

    TeaStatus status = tea_layer_config_init(&config);

    if (status != TEA_SUCCESS) {
        tensor_free(weights);
        tensor_free(bias);
        return NULL;
    }

    config.input_size = 2;
    config.output_size = 2;
    config.use_bias = use_bias;

    TeaLayer *layer = NULL;

    status = tea_layer_create(
        weights,
        bias,
        &config,
        &layer
    );

    tensor_free(weights);
    tensor_free(bias);

    if (status != TEA_SUCCESS) {
        tea_layer_free(layer);
        return NULL;
    }

    return layer;
}


/*
 * Tao input va connections cho test.
 *
 * Input shape:       [1, 2]
 * Connections shape: [2, 2]
 */
static int create_test_inputs(
    Tensor **input,
    Tensor **connections)
{
    const float input_values[] = {
        1.0f, 0.0f
    };

    const float connection_values[] = {
        1.0f, 1.0f,
        1.0f, 0.0f
    };

    *input = create_tensor_2d(
        1,
        2,
        input_values
    );

    *connections = create_tensor_2d(
        2,
        2,
        connection_values
    );

    if (*input == NULL || *connections == NULL) {
        tensor_free(*input);
        tensor_free(*connections);

        *input = NULL;
        *connections = NULL;

        return 0;
    }

    return 1;
}


/* =========================================
 * 2. Test Forward With Bias
 * ========================================= */

/*
 * Input:
 * X = [1, 0]
 *
 * Weights:
 * W = [-2, 1]
 *     [ 3, 4]
 *
 * Connections:
 * C = [1, 1]
 *     [1, 0]
 *
 * Effective weights:
 * W_eff = [-2, 1]
 *         [ 3, 0]
 *
 * Matrix multiplication:
 * X * W_eff = [-2, 1]
 *
 * Bias:
 * B = [1, -2]
 *
 * After bias:
 * Z = [-1, -1]
 *
 * Output:
 * Y = [0, 0]
 *
 * MUL = 8
 * ADD = 6
 * CMP = 10
 */
static void test_wrapper_forward_with_bias(void)
{
    printf("\n--- TEST 1: Forward With Bias ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    TeaLayer *layer = create_test_layer(1);

    Tensor *input = NULL;
    Tensor *connections = NULL;
    Tensor *output = NULL;

    CHECK(layer != NULL);

    if (layer == NULL) {
        return;
    }

    CHECK(create_test_inputs(&input, &connections));

    if (input == NULL || connections == NULL) {
        tea_layer_free(layer);
        tensor_free(input);
        tensor_free(connections);
        return;
    }

    ComputeStatus status = compute_run_tea_layer(
        &engine,
        layer,
        input,
        connections,
        &output
    );

    CHECK_EQ(status, COMPUTE_OK);
    CHECK(output != NULL);

    if (output != NULL) {

        CHECK_EQ(output->dtype, TENSOR_FLOAT32);
        CHECK_EQ(output->ndim, 2);
        CHECK_EQ(output->shape[0], 1);
        CHECK_EQ(output->shape[1], 2);

        CHECK(float_equal(
            ((float *)output->data)[0],
            0.0f
        ));

        CHECK(float_equal(
            ((float *)output->data)[1],
            0.0f
        ));
    }

    ComputeStats stats;

    status = compute_get_stats(&engine, &stats);

    CHECK_EQ(status, COMPUTE_OK);

    CHECK_EQ(stats.compute_calls, 1);
    CHECK_EQ(stats.operations.mul_count, 8);
    CHECK_EQ(stats.operations.add_count, 6);
    CHECK_EQ(stats.operations.cmp_count, 10);

    CHECK_EQ(
        compute_total_arithmetic_ops(&engine),
        14
    );

    tea_layer_free(layer);
    tensor_free(input);
    tensor_free(connections);
    tensor_free(output);
}


/* =========================================
 * 3. Test Forward Without Bias
 * ========================================= */

/*
 * Khi khong su dung bias:
 *
 * Matrix multiplication:
 * [-2, 1]
 *
 * Output:
 * [0, 1]
 *
 * MUL = 8
 * ADD = 4
 * CMP = 10
 */
static void test_wrapper_forward_without_bias(void)
{
    printf("\n--- TEST 2: Forward Without Bias ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    TeaLayer *layer = create_test_layer(0);

    Tensor *input = NULL;
    Tensor *connections = NULL;
    Tensor *output = NULL;

    CHECK(layer != NULL);

    if (layer == NULL) {
        return;
    }

    CHECK(create_test_inputs(&input, &connections));

    if (input == NULL || connections == NULL) {
        tea_layer_free(layer);
        tensor_free(input);
        tensor_free(connections);
        return;
    }

    ComputeStatus status = compute_run_tea_layer(
        &engine,
        layer,
        input,
        connections,
        &output
    );

    CHECK_EQ(status, COMPUTE_OK);
    CHECK(output != NULL);

    if (output != NULL) {

        CHECK(float_equal(
            ((float *)output->data)[0],
            0.0f
        ));

        CHECK(float_equal(
            ((float *)output->data)[1],
            1.0f
        ));
    }

    CHECK_EQ(engine.stats.compute_calls, 1);
    CHECK_EQ(engine.stats.operations.mul_count, 8);
    CHECK_EQ(engine.stats.operations.add_count, 4);
    CHECK_EQ(engine.stats.operations.cmp_count, 10);

    tea_layer_free(layer);
    tensor_free(input);
    tensor_free(connections);
    tensor_free(output);
}


/* =========================================
 * 4. Test Multiple Compute Calls
 * ========================================= */

/*
 * Goi Wrapper 3 lan.
 *
 * Expected:
 * compute_calls = 3
 *
 * MUL = 24
 * ADD = 18
 * CMP = 30
 */
static void test_wrapper_compute_call_counter(void)
{
    printf("\n--- TEST 3: Compute Call Counter ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    TeaLayer *layer = create_test_layer(1);

    Tensor *input = NULL;
    Tensor *connections = NULL;

    CHECK(layer != NULL);

    if (layer == NULL) {
        return;
    }

    CHECK(create_test_inputs(&input, &connections));

    if (input == NULL || connections == NULL) {
        tea_layer_free(layer);
        tensor_free(input);
        tensor_free(connections);
        return;
    }

    for (int i = 0; i < 3; i++) {

        Tensor *output = NULL;

        ComputeStatus status = compute_run_tea_layer(
            &engine,
            layer,
            input,
            connections,
            &output
        );

        CHECK_EQ(status, COMPUTE_OK);
        CHECK(output != NULL);

        tensor_free(output);
    }

    CHECK_EQ(engine.stats.compute_calls, 3);
    CHECK_EQ(engine.stats.operations.mul_count, 24);
    CHECK_EQ(engine.stats.operations.add_count, 18);
    CHECK_EQ(engine.stats.operations.cmp_count, 30);

    tea_layer_free(layer);
    tensor_free(input);
    tensor_free(connections);
}


/* =========================================
 * 5. Test Invalid Input Shape
 * ========================================= */

/*
 * Input shape khong dung voi TeaLayer.
 *
 * Expected:
 * - Forward that bai.
 * - Output = NULL.
 * - Counters khong thay doi.
 */
static void test_wrapper_invalid_shape(void)
{
    printf("\n--- TEST 4: Invalid Input Shape ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    TeaLayer *layer = create_test_layer(1);

    const float invalid_values[] = {
        1.0f, 2.0f, 3.0f
    };

    const float connection_values[] = {
        1.0f, 1.0f,
        1.0f, 1.0f
    };

    Tensor *input = create_tensor_2d(
        1,
        3,
        invalid_values
    );

    Tensor *connections = create_tensor_2d(
        2,
        2,
        connection_values
    );

    Tensor *output = NULL;

    CHECK(layer != NULL);
    CHECK(input != NULL);
    CHECK(connections != NULL);

    if (layer == NULL ||
        input == NULL ||
        connections == NULL) {

        tea_layer_free(layer);
        tensor_free(input);
        tensor_free(connections);
        return;
    }

    ComputeStatus status = compute_run_tea_layer(
        &engine,
        layer,
        input,
        connections,
        &output
    );

    CHECK(status != COMPUTE_OK);
    CHECK(output == NULL);

    CHECK_EQ(engine.stats.compute_calls, 0);
    CHECK_EQ(engine.stats.operations.mul_count, 0);
    CHECK_EQ(engine.stats.operations.add_count, 0);
    CHECK_EQ(engine.stats.operations.cmp_count, 0);

    tea_layer_free(layer);
    tensor_free(input);
    tensor_free(connections);
}


/* =========================================
 * 6. Test Null Arguments
 * ========================================= */

/*
 * Kiem tra xu ly NULL.
 */
static void test_wrapper_null_arguments(void)
{
    printf("\n--- TEST 5: Null Arguments ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    Tensor *output = NULL;

    ComputeStatus status = compute_run_tea_layer(
        &engine,
        NULL,
        NULL,
        NULL,
        &output
    );

    CHECK_EQ(status, COMPUTE_ERR_NULL);

    CHECK_EQ(engine.stats.compute_calls, 0);
    CHECK_EQ(engine.stats.operations.mul_count, 0);
    CHECK_EQ(engine.stats.operations.add_count, 0);
    CHECK_EQ(engine.stats.operations.cmp_count, 0);
}


/* =========================================
 * 7. Test Statistics After Failure
 * ========================================= */

/*
 * Sau khi forward that bai:
 * Tat ca counters phai giu nguyen.
 */
static void test_wrapper_stats_after_failure(void)
{
    printf("\n--- TEST 6: Statistics After Failure ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    compute_count_mul(&engine, 5);
    compute_count_add(&engine, 3);
    compute_count_cmp(&engine, 2);

    TeaLayer *layer = create_test_layer(1);

    Tensor *input = NULL;
    Tensor *connections = NULL;

    CHECK(layer != NULL);

    if (layer == NULL) {
        return;
    }

    CHECK(create_test_inputs(&input, &connections));

    if (input == NULL || connections == NULL) {
        tea_layer_free(layer);
        tensor_free(input);
        tensor_free(connections);
        return;
    }

    /*
     * Truyen input NULL de tao loi.
     */
    Tensor *output = NULL;

    ComputeStatus status = compute_run_tea_layer(
        &engine,
        layer,
        NULL,
        connections,
        &output
    );

    CHECK_EQ(status, COMPUTE_ERR_NULL);
    CHECK(output == NULL);

    CHECK_EQ(engine.stats.compute_calls, 0);
    CHECK_EQ(engine.stats.operations.mul_count, 5);
    CHECK_EQ(engine.stats.operations.add_count, 3);
    CHECK_EQ(engine.stats.operations.cmp_count, 2);

    tea_layer_free(layer);
    tensor_free(input);
    tensor_free(connections);
}


/* =========================================
 * 8. Main
 * ========================================= */

int main(void)
{
    printf("\n");
    printf("=========================================\n");
    printf("       COMPUTE WRAPPER TEST SUITE        \n");
    printf("=========================================\n");

    RUN(test_wrapper_forward_with_bias);
    RUN(test_wrapper_forward_without_bias);
    RUN(test_wrapper_compute_call_counter);
    RUN(test_wrapper_invalid_shape);
    RUN(test_wrapper_null_arguments);
    RUN(test_wrapper_stats_after_failure);

    return TEST_RESULT();

    return 0;
}
