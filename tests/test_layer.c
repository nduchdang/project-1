
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>

#include "tensor.h"
#include "tea_layer.h"

/* =========================================================
 * TEST UTILITIES
 * ========================================================= */

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST_ASSERT(condition, message)                 \
    do {                                                \
        if (condition) {                                \
            printf("[PASS] %s\n", message);             \
            tests_passed++;                             \
        } else {                                        \
            printf("[FAIL] %s\n", message);             \
            tests_failed++;                             \
        }                                               \
    } while (0)


static void tensor_set(Tensor *tensor, size_t index, float value)
{
    assert(tensor != NULL);
    assert(index < tensor->num_elements);

    if (tensor->dtype == TENSOR_FLOAT32) {
        ((float *)tensor->data)[index] = value;
    } else if (tensor->dtype == TENSOR_INT8) {
        ((int8_t *)tensor->data)[index] = (int8_t)value;
    }
}


static float tensor_get(const Tensor *tensor, size_t index)
{
    assert(tensor != NULL);
    assert(index < tensor->num_elements);

    if (tensor->dtype == TENSOR_FLOAT32) {
        return ((const float *)tensor->data)[index];
    } else if (tensor->dtype == TENSOR_INT8) {
        return (float)((const int8_t *)tensor->data)[index];
    }

    return 0.0f;
}


static int tensor_value_equals(
    const Tensor *tensor,
    size_t index,
    float expected,
    float tolerance
)
{
    if (tensor == NULL || index >= tensor->num_elements) {
        return 0;
    }

    return fabsf(tensor_get(tensor, index) - expected) <= tolerance;
}


static Tensor *create_tensor_2d(
    int rows,
    int cols,
    TensorDType dtype,
    const float *values
)
{
    int shape[2] = { rows, cols };

    Tensor *tensor = tensor_create(2, shape, dtype);

    if (tensor == NULL) {
        return NULL;
    }

    for (size_t i = 0; i < tensor->num_elements; i++) {
        tensor_set(tensor, i, values[i]);
    }

    return tensor;
}


static Tensor *create_tensor_1d(
    int length,
    TensorDType dtype,
    const float *values
)
{
    int shape[1] = { length };

    Tensor *tensor = tensor_create(1, shape, dtype);

    if (tensor == NULL) {
        return NULL;
    }

    for (size_t i = 0; i < tensor->num_elements; i++) {
        tensor_set(tensor, i, values[i]);
    }

    return tensor;
}


/* =========================================================
 * TEST 1: CONFIG INITIALIZATION
 * ========================================================= */

static void test_config_init(void)
{
    printf("\n--- TEST 1: Config initialization ---\n");

    TeaLayerConfig config;

    TeaStatus status = tea_layer_config_init(&config);

    TEST_ASSERT(
        status == TEA_SUCCESS,
        "tea_layer_config_init returns TEA_SUCCESS"
    );

    TEST_ASSERT(
        config.use_bias == 1,
        "Default configuration enables bias"
    );

    TEST_ASSERT(
        config.connection_min <= config.connection_max,
        "Connection minimum does not exceed maximum"
    );
}


/* =========================================================
 * TEST 2: ROUND INPUT
 * ========================================================= */

static void test_round_input(void)
{
    printf("\n--- TEST 2: Round input ---\n");

    /*
     * Expected behavior of the current C implementation:
     * round half to even.
     *
     * 0.2  -> 0
     * 0.5  -> 0
     * 1.5  -> 2
     * 2.5  -> 2
     * 2.8  -> 3
     * -0.5 -> 0
     */

    float values[] = {
        0.2f,
        0.5f,
        1.5f,
        2.5f,
        2.8f,
        -0.5f
    };

    Tensor *input = create_tensor_1d(
        6,
        TENSOR_FLOAT32,
        values
    );

    Tensor *output = NULL;

    TEST_ASSERT(input != NULL, "Create input tensor");

    if (input == NULL) {
        return;
    }

    TeaStatus status = tea_round_input(
        input,
        0.5f,
        &output
    );

    TEST_ASSERT(
        status == TEA_SUCCESS,
        "tea_round_input returns TEA_SUCCESS"
    );

    TEST_ASSERT(
        output != NULL,
        "Rounded output tensor is created"
    );

    if (output != NULL) {
        TEST_ASSERT(
            output->num_elements == 6,
            "Rounded output has 6 elements"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 0, 0.0f, 0.001f),
            "0.2 rounds to 0"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 1, 0.0f, 0.001f),
            "0.5 rounds to 0"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 2, 2.0f, 0.001f),
            "1.5 rounds to 2"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 3, 2.0f, 0.001f),
            "2.5 rounds to 2"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 4, 3.0f, 0.001f),
            "2.8 rounds to 3"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 5, 0.0f, 0.001f),
            "-0.5 rounds to 0"
        );
    }

    tensor_free(input);
    tensor_free(output);
}


/* =========================================================
 * TEST 3: PROCESS CONNECTIONS
 * ========================================================= */

static void test_process_connections(void)
{
    printf("\n--- TEST 3: Process connections ---\n");

    /*
     * Current implementation:
     * 1. Round values.
     * 2. Clip values to [0, 1].
     *
     * Input:  -1.0, 0.2, 0.8, 1.0, 2.0
     * Output:  0,   0,   1,   1,   1
     */

    float values[] = {
        -1.0f,
        0.2f,
        0.8f,
        1.0f,
        2.0f
    };

    Tensor *connections = create_tensor_1d(
        5,
        TENSOR_FLOAT32,
        values
    );

    Tensor *output = NULL;

    TEST_ASSERT(
        connections != NULL,
        "Create connections tensor"
    );

    if (connections == NULL) {
        return;
    }

    TeaStatus status = tea_process_connections(
        connections,
        0.5f,
        0.0f,
        1.0f,
        &output
    );

    TEST_ASSERT(
        status == TEA_SUCCESS,
        "tea_process_connections returns TEA_SUCCESS"
    );

    TEST_ASSERT(
        output != NULL,
        "Processed connections tensor is created"
    );

    if (output != NULL) {
        TEST_ASSERT(
            tensor_value_equals(output, 0, 0.0f, 0.001f),
            "Negative connection is clipped to 0"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 1, 0.0f, 0.001f),
            "0.2 is rounded to 0"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 2, 1.0f, 0.001f),
            "0.8 is rounded to 1"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 3, 1.0f, 0.001f),
            "1.0 remains 1"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 4, 1.0f, 0.001f),
            "Value above 1 is clipped to 1"
        );
    }

    tensor_free(connections);
    tensor_free(output);
}


/* =========================================================
 * TEST 4: COMPUTE EFFECTIVE WEIGHTS
 * ========================================================= */

static void test_compute_weighted_sum(void)
{
    printf("\n--- TEST 4: Compute effective weights ---\n");

    /*
     * Weights:
     *
     * -2  1
     *  3  4
     *
     * Connections:
     *
     * 1  1
     * 1  0
     *
     * Element-wise result:
     *
     * -2  1
     *  3  0
     */

    float weight_values[] = {
        -2.0f, 1.0f,
         3.0f, 4.0f
    };

    float connection_values[] = {
        1.0f, 1.0f,
        1.0f, 0.0f
    };

    Tensor *weights = create_tensor_2d(
        2,
        2,
        TENSOR_FLOAT32,
        weight_values
    );

    Tensor *connections = create_tensor_2d(
        2,
        2,
        TENSOR_FLOAT32,
        connection_values
    );

    Tensor *output = NULL;

    TEST_ASSERT(
        weights != NULL && connections != NULL,
        "Create weights and connections"
    );

    if (weights == NULL || connections == NULL) {
        tensor_free(weights);
        tensor_free(connections);
        return;
    }

    TeaStatus status = tea_compute_weighted_sum(
        weights,
        connections,
        &output
    );

    TEST_ASSERT(
        status == TEA_SUCCESS,
        "tea_compute_weighted_sum returns TEA_SUCCESS"
    );

    TEST_ASSERT(
        output != NULL,
        "Effective weights tensor is created"
    );

    if (output != NULL) {
        TEST_ASSERT(
            tensor_value_equals(output, 0, -2.0f, 0.001f),
            "Effective weight [0,0] equals -2"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 1, 1.0f, 0.001f),
            "Effective weight [0,1] equals 1"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 2, 3.0f, 0.001f),
            "Effective weight [1,0] equals 3"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 3, 0.0f, 0.001f),
            "Effective weight [1,1] equals 0"
        );
    }

    tensor_free(weights);
    tensor_free(connections);
    tensor_free(output);
}


/* =========================================================
 * TEST 5: APPLY BIAS
 * ========================================================= */

static void test_apply_bias(void)
{
    printf("\n--- TEST 5: Apply bias ---\n");

    /*
     * Weighted sum:
     *
     * 10  20
     * 30  40
     *
     * Bias:
     *
     * 1  -2
     *
     * Expected output:
     *
     * 11  18
     * 31  38
     */

    float sum_values[] = {
        10.0f, 20.0f,
        30.0f, 40.0f
    };

    float bias_values[] = {
        1.0f,
       -2.0f
    };

    Tensor *weighted_sum = create_tensor_2d(
        2,
        2,
        TENSOR_FLOAT32,
        sum_values
    );

    Tensor *bias = create_tensor_1d(
        2,
        TENSOR_FLOAT32,
        bias_values
    );

    Tensor *output = NULL;

    TEST_ASSERT(
        weighted_sum != NULL && bias != NULL,
        "Create weighted sum and bias"
    );

    if (weighted_sum == NULL || bias == NULL) {
        tensor_free(weighted_sum);
        tensor_free(bias);
        return;
    }

    TeaStatus status = tea_apply_bias(
        weighted_sum,
        bias,
        &output
    );

    TEST_ASSERT(
        status == TEA_SUCCESS,
        "tea_apply_bias returns TEA_SUCCESS"
    );

    TEST_ASSERT(
        output != NULL,
        "Output tensor with bias is created"
    );

    if (output != NULL) {
        TEST_ASSERT(
            tensor_value_equals(output, 0, 11.0f, 0.001f),
            "First element equals 11"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 1, 18.0f, 0.001f),
            "Second element equals 18"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 2, 31.0f, 0.001f),
            "Third element equals 31"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 3, 38.0f, 0.001f),
            "Fourth element equals 38"
        );
    }

    tensor_free(weighted_sum);
    tensor_free(bias);
    tensor_free(output);
}


/* =========================================================
 * TEST 6: INFERENCE OUTPUT
 * ========================================================= */

static void test_inference_output(void)
{
    printf("\n--- TEST 6: Inference output ---\n");

    /*
     * Current implementation:
     *
     * value >= 0 -> 1
     * value <  0 -> 0
     *
     * Input:
     * -1.0, -0.1, 0.0, 0.1, 1.0
     *
     * Expected:
     *  0,    0,   1,   1,   1
     */

    float values[] = {
        -1.0f,
        -0.1f,
         0.0f,
         0.1f,
         1.0f
    };

    Tensor *input = create_tensor_1d(
        5,
        TENSOR_FLOAT32,
        values
    );

    Tensor *output = NULL;

    TEST_ASSERT(
        input != NULL,
        "Create inference input"
    );

    if (input == NULL) {
        return;
    }

    TeaStatus status = tea_inference_output(
        input,
        0.5f,
        &output
    );

    TEST_ASSERT(
        status == TEA_SUCCESS,
        "tea_inference_output returns TEA_SUCCESS"
    );

    TEST_ASSERT(
        output != NULL,
        "Inference output tensor is created"
    );

    if (output != NULL) {
        TEST_ASSERT(
            tensor_value_equals(output, 0, 0.0f, 0.001f),
            "Negative value produces 0"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 1, 0.0f, 0.001f),
            "Small negative value produces 0"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 2, 1.0f, 0.001f),
            "Zero produces 1"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 3, 1.0f, 0.001f),
            "Positive value produces 1"
        );

        TEST_ASSERT(
            tensor_value_equals(output, 4, 1.0f, 0.001f),
            "Large positive value produces 1"
        );
    }

    tensor_free(input);
    tensor_free(output);
}


/* =========================================================
 * TEST 7: COMPLETE TEA LAYER FORWARD
 * ========================================================= */

static void test_layer_forward(void)
{
    printf("\n--- TEST 7: Complete TeaLayer forward ---\n");

    /*
     * Input:
     *
     * X = [1, 0]
     *
     * Weights:
     *
     * W = -2  1
     *      3  4
     *
     * Connections:
     *
     * C = 1  1
     *     1  0
     *
     * Effective weights:
     *
     * W_eff = -2  1
     *          3  0
     *
     * Matrix multiplication:
     *
     * X * W_eff = [-2, 1]
     *
     * Bias:
     *
     * B = [1, -2]
     *
     * After bias:
     *
     * Z = [-1, -1]
     *
     * Binary output:
     *
     * Y = [0, 0]
     */

    float weight_values[] = {
        -2.0f, 1.0f,
         3.0f, 4.0f
    };

    float bias_values[] = {
         1.0f,
        -2.0f
    };

    float input_values[] = {
        1.0f, 0.0f
    };

    float connection_values[] = {
        1.0f, 1.0f,
        1.0f, 0.0f
    };

    Tensor *weights = create_tensor_2d(
        2,
        2,
        TENSOR_FLOAT32,
        weight_values
    );

    Tensor *bias = create_tensor_1d(
        2,
        TENSOR_FLOAT32,
        bias_values
    );

    Tensor *input = create_tensor_2d(
        1,
        2,
        TENSOR_FLOAT32,
        input_values
    );

    Tensor *connections = create_tensor_2d(
        2,
        2,
        TENSOR_FLOAT32,
        connection_values
    );

    Tensor *output = NULL;
    TeaLayer *layer = NULL;

    TEST_ASSERT(
        weights != NULL &&
        bias != NULL &&
        input != NULL &&
        connections != NULL,
        "Create all forward input tensors"
    );

    if (weights == NULL ||
        bias == NULL ||
        input == NULL ||
        connections == NULL) {

        tensor_free(weights);
        tensor_free(bias);
        tensor_free(input);
        tensor_free(connections);
        return;
    }

    TeaLayerConfig config;

    TeaStatus status = tea_layer_config_init(&config);

    TEST_ASSERT(
        status == TEA_SUCCESS,
        "Initialize TeaLayer configuration"
    );

    config.input_size = 2;
    config.output_size = 2;
    config.use_bias = 1;

    status = tea_layer_create(
        weights,
        bias,
        &config,
        &layer
    );

    TEST_ASSERT(
        status == TEA_SUCCESS,
        "Create TeaLayer successfully"
    );

    TEST_ASSERT(
        layer != NULL,
        "TeaLayer instance is created"
    );

    if (layer != NULL) {
        TEST_ASSERT(
            tea_layer_validate(layer) == TEA_SUCCESS,
            "TeaLayer validation succeeds"
        );

        status = tea_layer_forward(
            layer,
            input,
            connections,
            &output
        );

        TEST_ASSERT(
            status == TEA_SUCCESS,
            "tea_layer_forward returns TEA_SUCCESS"
        );

        TEST_ASSERT(
            output != NULL,
            "Forward output tensor is created"
        );

        if (output != NULL) {
            TEST_ASSERT(
                output->ndim == 2,
                "Forward output has 2 dimensions"
            );

            TEST_ASSERT(
                output->shape[0] == 1 &&
                output->shape[1] == 2,
                "Forward output shape is [1, 2]"
            );

            TEST_ASSERT(
                tensor_value_equals(output, 0, 0.0f, 0.001f),
                "Forward output element 0 equals 0"
            );

            TEST_ASSERT(
                tensor_value_equals(output, 1, 0.0f, 0.001f),
                "Forward output element 1 equals 0"
            );
        }
    }

    tea_layer_free(layer);

    tensor_free(weights);
    tensor_free(bias);
    tensor_free(input);
    tensor_free(connections);
    tensor_free(output);
}


/* =========================================================
 * TEST 8: INVALID INPUT SHAPE
 * ========================================================= */

static void test_invalid_shape(void)
{
    printf("\n--- TEST 8: Invalid input shape ---\n");

    float weight_values[] = {
        1.0f, 2.0f,
        3.0f, 4.0f
    };

    float input_values[] = {
        1.0f, 2.0f, 3.0f
    };

    float connection_values[] = {
        1.0f, 1.0f,
        1.0f, 1.0f
    };

    Tensor *weights = create_tensor_2d(
        2,
        2,
        TENSOR_FLOAT32,
        weight_values
    );

    Tensor *input = create_tensor_2d(
        1,
        3,
        TENSOR_FLOAT32,
        input_values
    );

    Tensor *connections = create_tensor_2d(
        2,
        2,
        TENSOR_FLOAT32,
        connection_values
    );

    Tensor *output = NULL;
    TeaLayer *layer = NULL;

    if (weights == NULL ||
        input == NULL ||
        connections == NULL) {

        printf("[FAIL] Could not create invalid-shape test tensors\n");
        tests_failed++;

        tensor_free(weights);
        tensor_free(input);
        tensor_free(connections);
        return;
    }

    TeaLayerConfig config;

    tea_layer_config_init(&config);

    config.input_size = 2;
    config.output_size = 2;
    config.use_bias = 0;

    TeaStatus status = tea_layer_create(
        weights,
        NULL,
        &config,
        &layer
    );

    TEST_ASSERT(
        status == TEA_SUCCESS,
        "Create layer without bias"
    );

    if (layer != NULL) {
        status = tea_layer_forward(
            layer,
            input,
            connections,
            &output
        );

        TEST_ASSERT(
            status != TEA_SUCCESS,
            "Forward rejects input with incorrect shape"
        );

        TEST_ASSERT(
            output == NULL,
            "No output is returned for invalid input shape"
        );
    }

    tea_layer_free(layer);

    tensor_free(weights);
    tensor_free(input);
    tensor_free(connections);
    tensor_free(output);
}


/* =========================================================
 * MAIN
 * ========================================================= */

int main(void)
{
    printf("========================================\n");
    printf("       TEA LAYER UNIT TESTS\n");
    printf("========================================\n");

    test_config_init();
    test_round_input();
    test_process_connections();
    test_compute_weighted_sum();
    test_apply_bias();
    test_inference_output();
    test_layer_forward();
    test_invalid_shape();

    printf("\n========================================\n");
    printf("             TEST SUMMARY\n");
    printf("========================================\n");

    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);

    if (tests_failed == 0) {
        printf("\nALL TESTS PASSED!\n");
        return 0;
    }

    printf("\nSOME TESTS FAILED!\n");
    return 1;
}
