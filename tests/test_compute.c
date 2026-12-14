
#include <stdio.h>
#include <stdint.h>

#include "tensor.h"
#include "compute.h"
#include "test_util.h"

/* =========================================
 * 1. Helper Functions
 * ========================================= */

/*
 * Tao Tensor 1 chieu.
 */
static Tensor *create_tensor_1d(
    int size,
    TensorDType dtype)
{
    int shape[1] = {size};

    return tensor_create(1, shape, dtype);
}


/*
 * Gan du lieu FLOAT32 cho Tensor.
 */
static void tensor_set_float32(
    Tensor *tensor,
    const float *values,
    size_t count)
{
    if (tensor == NULL || values == NULL) {
        return;
    }

    if (tensor->dtype != TENSOR_FLOAT32 ||
        tensor->num_elements != count) {
        return;
    }

    float *data = (float *)tensor->data;

    for (size_t i = 0; i < count; i++) {
        data[i] = values[i];
    }
}


/*
 * Gan du lieu INT8 cho Tensor.
 */
static void tensor_set_int8(
    Tensor *tensor,
    const int8_t *values,
    size_t count)
{
    if (tensor == NULL || values == NULL) {
        return;
    }

    if (tensor->dtype != TENSOR_INT8 ||
        tensor->num_elements != count) {
        return;
    }

    int8_t *data = (int8_t *)tensor->data;

    for (size_t i = 0; i < count; i++) {
        data[i] = values[i];
    }
}


/*
 * So sanh hai gia tri FLOAT32.
 */
static int float_equal(float a, float b)
{
    float diff = a - b;

    if (diff < 0.0f) {
        diff = -diff;
    }

    return diff < 0.0001f;
}


/* =========================================
 * 2. Test FLOAT32 Dot Product
 * ========================================= */

/*
 * Input:
 * x = [1, 2, 3, 4]
 *
 * Weight:
 * w = [2, 3, 4, 5]
 *
 * Expected:
 * y = 40
 *
 * MUL = 4
 * ADD = 3
 * CMP = 0
 */
static void test_compute_dot_product_float32(void)
{
    printf("\n--- TEST 1: FLOAT32 Dot Product ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    const float input_values[] = {
        1.0f, 2.0f, 3.0f, 4.0f
    };

    const float weight_values[] = {
        2.0f, 3.0f, 4.0f, 5.0f
    };

    Tensor *input = create_tensor_1d(
        4,
        TENSOR_FLOAT32
    );

    Tensor *weight = create_tensor_1d(
        4,
        TENSOR_FLOAT32
    );

    Tensor *output = NULL;

    CHECK(input != NULL);
    CHECK(weight != NULL);

    if (input == NULL || weight == NULL) {
        tensor_free(input);
        tensor_free(weight);
        return;
    }

    tensor_set_float32(
        input,
        input_values,
        4
    );

    tensor_set_float32(
        weight,
        weight_values,
        4
    );

    ComputeStatus status = compute_dot_product(
        &engine,
        input,
        weight,
        &output
    );

    CHECK_EQ(status, COMPUTE_OK);
    CHECK(output != NULL);

    if (output != NULL) {

        CHECK(tensor_is_valid(output));

        CHECK_EQ(output->dtype, TENSOR_FLOAT32);
        CHECK_EQ(output->ndim, 1);
        CHECK_EQ(output->shape[0], 1);
        CHECK_EQ(output->num_elements, 1);

        float result = ((float *)output->data)[0];

        CHECK(float_equal(result, 40.0f));
    }

    ComputeStats stats;

    status = compute_get_stats(&engine, &stats);

    CHECK_EQ(status, COMPUTE_OK);

    CHECK_EQ(stats.compute_calls, 1);
    CHECK_EQ(stats.operations.mul_count, 4);
    CHECK_EQ(stats.operations.add_count, 3);
    CHECK_EQ(stats.operations.cmp_count, 0);

    CHECK_EQ(
        compute_total_arithmetic_ops(&engine),
        7
    );

    tensor_free(input);
    tensor_free(weight);
    tensor_free(output);
}


/* =========================================
 * 3. Test INT8 Dot Product
 * ========================================= */

/*
 * Input:
 * x = [1, 2, 3, 4]
 *
 * Weight:
 * w = [2, 3, 4, 5]
 *
 * Expected:
 * y = 40
 *
 * Output van la FLOAT32.
 */
static void test_compute_dot_product_int8(void)
{
    printf("\n--- TEST 2: INT8 Dot Product ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    const int8_t input_values[] = {
        1, 2, 3, 4
    };

    const int8_t weight_values[] = {
        2, 3, 4, 5
    };

    Tensor *input = create_tensor_1d(
        4,
        TENSOR_INT8
    );

    Tensor *weight = create_tensor_1d(
        4,
        TENSOR_INT8
    );

    Tensor *output = NULL;

    CHECK(input != NULL);
    CHECK(weight != NULL);

    if (input == NULL || weight == NULL) {
        tensor_free(input);
        tensor_free(weight);
        return;
    }

    tensor_set_int8(
        input,
        input_values,
        4
    );

    tensor_set_int8(
        weight,
        weight_values,
        4
    );

    ComputeStatus status = compute_dot_product(
        &engine,
        input,
        weight,
        &output
    );

    CHECK_EQ(status, COMPUTE_OK);
    CHECK(output != NULL);

    if (output != NULL) {

        CHECK_EQ(output->dtype, TENSOR_FLOAT32);

        float result = ((float *)output->data)[0];

        CHECK(float_equal(result, 40.0f));
    }

    ComputeStats stats;

    status = compute_get_stats(&engine, &stats);

    CHECK_EQ(status, COMPUTE_OK);

    CHECK_EQ(stats.compute_calls, 1);
    CHECK_EQ(stats.operations.mul_count, 4);
    CHECK_EQ(stats.operations.add_count, 3);

    CHECK_EQ(
        compute_total_arithmetic_ops(&engine),
        7
    );

    tensor_free(input);
    tensor_free(weight);
    tensor_free(output);
}


/* =========================================
 * 4. Test Compute Call Counter
 * ========================================= */

/*
 * Goi Compute Engine 3 lan.
 *
 * Expected:
 * compute_calls = 3
 */
static void test_compute_call_counter(void)
{
    printf("\n--- TEST 3: Compute Call Counter ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    const float input_values[] = {
        1.0f, 2.0f
    };

    const float weight_values[] = {
        3.0f, 4.0f
    };

    Tensor *input = create_tensor_1d(
        2,
        TENSOR_FLOAT32
    );

    Tensor *weight = create_tensor_1d(
        2,
        TENSOR_FLOAT32
    );

    CHECK(input != NULL);
    CHECK(weight != NULL);

    if (input == NULL || weight == NULL) {
        tensor_free(input);
        tensor_free(weight);
        return;
    }

    tensor_set_float32(input, input_values, 2);
    tensor_set_float32(weight, weight_values, 2);

    for (int i = 0; i < 3; i++) {

        Tensor *output = NULL;

        ComputeStatus status = compute_dot_product(
            &engine,
            input,
            weight,
            &output
        );

        CHECK_EQ(status, COMPUTE_OK);
        CHECK(output != NULL);

        tensor_free(output);
    }

    ComputeStats stats;

    ComputeStatus status = compute_get_stats(
        &engine,
        &stats
    );

    CHECK_EQ(status, COMPUTE_OK);
    CHECK_EQ(stats.compute_calls, 3);

    /* Moi lan co 2 MUL va 1 ADD */
    CHECK_EQ(stats.operations.mul_count, 6);
    CHECK_EQ(stats.operations.add_count, 3);

    CHECK_EQ(
        compute_total_arithmetic_ops(&engine),
        9
    );

    tensor_free(input);
    tensor_free(weight);
}


/* =========================================
 * 5. Test Operation Counter API
 * ========================================= */

/*
 * Kiem tra cac ham dem phep toan.
 */
static void test_operation_counter_api(void)
{
    printf("\n--- TEST 4: Operation Counter API ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    compute_count_mul(&engine, 5);
    compute_count_add(&engine, 3);
    compute_count_cmp(&engine, 2);

    ComputeStats stats;

    ComputeStatus status = compute_get_stats(
        &engine,
        &stats
    );

    CHECK_EQ(status, COMPUTE_OK);

    CHECK_EQ(stats.operations.mul_count, 5);
    CHECK_EQ(stats.operations.add_count, 3);
    CHECK_EQ(stats.operations.cmp_count, 2);

    CHECK_EQ(
        compute_total_arithmetic_ops(&engine),
        8
    );

    /* Operation counter API khong tu tang compute_calls */
    CHECK_EQ(stats.compute_calls, 0);
}


/* =========================================
 * 6. Test Reset Statistics
 * ========================================= */

/*
 * Sau khi reset:
 * - Compute calls = 0
 * - MUL = 0
 * - ADD = 0
 * - CMP = 0
 */
static void test_compute_reset_stats(void)
{
    printf("\n--- TEST 5: Reset Compute Statistics ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    compute_count_mul(&engine, 10);
    compute_count_add(&engine, 5);
    compute_count_cmp(&engine, 2);

    engine.stats.compute_calls = 3;

    compute_reset_stats(&engine);

    ComputeStats stats;

    ComputeStatus status = compute_get_stats(
        &engine,
        &stats
    );

    CHECK_EQ(status, COMPUTE_OK);

    CHECK_EQ(stats.compute_calls, 0);
    CHECK_EQ(stats.operations.mul_count, 0);
    CHECK_EQ(stats.operations.add_count, 0);
    CHECK_EQ(stats.operations.cmp_count, 0);

    CHECK_EQ(
        compute_total_arithmetic_ops(&engine),
        0
    );
}


/* =========================================
 * 7. Test Shape Mismatch
 * ========================================= */

/*
 * Input co 3 phan tu.
 * Weight co 4 phan tu.
 *
 * Expected:
 * COMPUTE_ERR_SHAPE_MISMATCH.
 */
static void test_compute_shape_mismatch(void)
{
    printf("\n--- TEST 6: Shape Mismatch ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    Tensor *input = create_tensor_1d(
        3,
        TENSOR_FLOAT32
    );

    Tensor *weight = create_tensor_1d(
        4,
        TENSOR_FLOAT32
    );

    Tensor *output = NULL;

    CHECK(input != NULL);
    CHECK(weight != NULL);

    if (input == NULL || weight == NULL) {
        tensor_free(input);
        tensor_free(weight);
        return;
    }

    ComputeStatus status = compute_dot_product(
        &engine,
        input,
        weight,
        &output
    );

    CHECK_EQ(status, COMPUTE_ERR_SHAPE_MISMATCH);
    CHECK(output == NULL);

    CHECK_EQ(engine.stats.compute_calls, 0);
    CHECK_EQ(engine.stats.operations.mul_count, 0);
    CHECK_EQ(engine.stats.operations.add_count, 0);

    tensor_free(input);
    tensor_free(weight);
}


/* =========================================
 * 8. Test Dtype Mismatch
 * ========================================= */

/*
 * Input FLOAT32.
 * Weight INT8.
 *
 * Expected:
 * COMPUTE_ERR_DTYPE.
 */
static void test_compute_dtype_mismatch(void)
{
    printf("\n--- TEST 7: Dtype Mismatch ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    Tensor *input = create_tensor_1d(
        2,
        TENSOR_FLOAT32
    );

    Tensor *weight = create_tensor_1d(
        2,
        TENSOR_INT8
    );

    Tensor *output = NULL;

    CHECK(input != NULL);
    CHECK(weight != NULL);

    if (input == NULL || weight == NULL) {
        tensor_free(input);
        tensor_free(weight);
        return;
    }

    ComputeStatus status = compute_dot_product(
        &engine,
        input,
        weight,
        &output
    );

    CHECK_EQ(status, COMPUTE_ERR_DTYPE);
    CHECK(output == NULL);

    CHECK_EQ(engine.stats.compute_calls, 0);
    CHECK_EQ(engine.stats.operations.mul_count, 0);
    CHECK_EQ(engine.stats.operations.add_count, 0);

    tensor_free(input);
    tensor_free(weight);
}


/* =========================================
 * 9. Test Null Arguments
 * ========================================= */

/*
 * Kiem tra xu ly NULL.
 */
static void test_compute_null_arguments(void)
{
    printf("\n--- TEST 8: Null Arguments ---\n");

    ComputeEngine engine;
    compute_init(&engine);

    Tensor *weight = create_tensor_1d(
        2,
        TENSOR_FLOAT32
    );

    Tensor *output = NULL;

    CHECK(weight != NULL);

    if (weight == NULL) {
        return;
    }

    ComputeStatus status = compute_dot_product(
        &engine,
        NULL,
        weight,
        &output
    );

    CHECK_EQ(status, COMPUTE_ERR_NULL);

    CHECK_EQ(engine.stats.compute_calls, 0);
    CHECK_EQ(engine.stats.operations.mul_count, 0);
    CHECK_EQ(engine.stats.operations.add_count, 0);

    tensor_free(weight);
}


/* =========================================
 * 10. Test Statistics Null Arguments
 * ========================================= */

/*
 * Kiem tra compute_get_stats voi NULL.
 */
static void test_compute_get_stats_null(void)
{
    printf("\n--- TEST 9: Get Stats Null Arguments ---\n");

    ComputeEngine engine;
    ComputeStats stats;

    compute_init(&engine);

    CHECK_EQ(
        compute_get_stats(NULL, &stats),
        COMPUTE_ERR_NULL
    );

    CHECK_EQ(
        compute_get_stats(&engine, NULL),
        COMPUTE_ERR_NULL
    );

    CHECK_EQ(
        compute_total_arithmetic_ops(NULL),
        0
    );
}


/* =========================================
 * 11. Main
 * ========================================= */

int main(void)
{
    printf("\n");
    printf("=========================================\n");
    printf("       COMPUTE ENGINE TEST SUITE         \n");
    printf("=========================================\n");

    RUN(test_compute_dot_product_float32);
    RUN(test_compute_dot_product_int8);
    RUN(test_compute_call_counter);
    RUN(test_operation_counter_api);
    RUN(test_compute_reset_stats);
    RUN(test_compute_shape_mismatch);
    RUN(test_compute_dtype_mismatch);
    RUN(test_compute_null_arguments);
    RUN(test_compute_get_stats_null);

    TEST_RESULT();

    return 0;
}
