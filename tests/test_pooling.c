#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "additive_pooling.h"
#include "ranc_status.h"
#include "test_util.h"
#include "tensor.h"

/* =========================================================
 * Helpers
 * ========================================================= */

static ranc_model_meta make_meta(void)
{
    ranc_model_meta meta;

    memset(&meta, 0, sizeof(meta));
    meta.num_classes = 10;
    meta.pooling_step = 10;

    return meta;
}

static Tensor *make_input(const float *values, int count)
{
    int shape[1];
    Tensor *tensor;

    shape[0] = count;
    tensor = tensor_create(1, shape, TENSOR_FLOAT32);

    if (tensor != NULL) {
        memcpy(tensor->data, values, (size_t)count * sizeof(float));
    }

    return tensor;
}

/* =========================================================
 * 1. Basic additive pooling
 * ========================================================= */

static void test_pooling_basic(void)
{
    float input_data[20];
    float scores[10];
    ranc_model_meta meta = make_meta();
    Tensor *input;
    int i;

    for (i = 0; i < 20; i++) {
        input_data[i] = (float)(i + 1);
    }

    input = make_input(input_data, 20);
    CHECK(input != NULL);

    if (input == NULL) {
        return;
    }

    CHECK_EQ(
        additive_pooling_compute(input, &meta, scores),
        RANC_OK
    );

    /* class c = input[c] + input[c + 10]. */
    for (i = 0; i < 10; i++) {
        CHECK_EQ((int)scores[i], (i + 1) + (i + 11));
    }

    tensor_free(input);
}

/* =========================================================
 * 2. Pooling with 30 outputs
 * ========================================================= */

static void test_pooling_three_groups(void)
{
    float input_data[30] = {0};
    float scores[10];
    ranc_model_meta meta = make_meta();
    Tensor *input;

    input_data[0] = 1.0f;
    input_data[10] = 2.0f;
    input_data[20] = 3.0f;

    input_data[5] = 4.0f;
    input_data[15] = 5.0f;
    input_data[25] = 6.0f;

    input = make_input(input_data, 30);
    CHECK(input != NULL);

    if (input == NULL) {
        return;
    }

    CHECK_EQ(
        additive_pooling_compute(input, &meta, scores),
        RANC_OK
    );

    CHECK_EQ((int)scores[0], 6);
    CHECK_EQ((int)scores[5], 15);
    CHECK_EQ((int)scores[1], 0);

    tensor_free(input);
}

/* =========================================================
 * 3. Prediction
 * ========================================================= */

static void test_prediction_basic(void)
{
    float scores[10] = {
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10
    };
    uint32_t prediction = 99;

    CHECK_EQ(
        additive_pooling_predict(scores, 10, &prediction),
        RANC_OK
    );

    CHECK_EQ(prediction, 9);
}

/* =========================================================
 * 4. Prediction tie
 * ========================================================= */

static void test_prediction_tie(void)
{
    float scores[10] = {
        5, 8, 3, 8, 1, 2, 0, 0, 0, 0
    };
    uint32_t prediction = 99;

    CHECK_EQ(
        additive_pooling_predict(scores, 10, &prediction),
        RANC_OK
    );

    /* Class 1 va 3 bang diem -> chon class 1. */
    CHECK_EQ(prediction, 1);
}

/* =========================================================
 * 5. All-zero scores
 * ========================================================= */

static void test_prediction_all_zero(void)
{
    float scores[10] = {0};
    uint32_t prediction = 99;

    CHECK_EQ(
        additive_pooling_predict(scores, 10, &prediction),
        RANC_OK
    );

    CHECK_EQ(prediction, 0);
}

/* =========================================================
 * 6. Invalid input
 * ========================================================= */

static void test_pooling_invalid_input(void)
{
    float scores[10];
    ranc_model_meta meta = make_meta();

    CHECK_EQ(
        additive_pooling_compute(NULL, &meta, scores),
        RANC_ERR_ARG
    );
}

/* =========================================================
 * 7. Invalid output count
 * ========================================================= */

static void test_pooling_invalid_output_count(void)
{
    float input_data[19] = {0};
    float scores[10];
    ranc_model_meta meta = make_meta();
    Tensor *input = make_input(input_data, 19);

    CHECK(input != NULL);

    if (input == NULL) {
        return;
    }

    CHECK_EQ(
        additive_pooling_compute(input, &meta, scores),
        RANC_ERR_RANGE
    );

    tensor_free(input);
}

/* =========================================================
 * 8. Negative input
 * ========================================================= */

static void test_pooling_negative_input(void)
{
    float input_data[10] = {0};
    float scores[10];
    ranc_model_meta meta = make_meta();
    Tensor *input;

    input_data[3] = -1.0f;
    input = make_input(input_data, 10);
    CHECK(input != NULL);

    if (input == NULL) {
        return;
    }

    CHECK_EQ(
        additive_pooling_compute(input, &meta, scores),
        RANC_ERR_RANGE
    );

    tensor_free(input);
}

/* =========================================================
 * 9. Invalid prediction input
 * ========================================================= */

static void test_prediction_invalid(void)
{
    float scores[10] = {0};
    uint32_t prediction = 99;

    CHECK_EQ(
        additive_pooling_predict(NULL, 10, &prediction),
        RANC_ERR_ARG
    );

    CHECK_EQ(
        additive_pooling_predict(scores, 0, &prediction),
        RANC_ERR_ARG
    );
}

/* =========================================================
 * Main
 * ========================================================= */

int main(void)
{
    RUN(test_pooling_basic);
    RUN(test_pooling_three_groups);
    RUN(test_prediction_basic);
    RUN(test_prediction_tie);
    RUN(test_prediction_all_zero);
    RUN(test_pooling_invalid_input);
    RUN(test_pooling_invalid_output_count);
    RUN(test_pooling_negative_input);
    RUN(test_prediction_invalid);

    printf("\nPooling tests: %s\n",
           TEST_RESULT() == 0 ? "PASS" : "FAIL");

    return TEST_RESULT();
}