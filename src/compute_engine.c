
#include "compute.h"

#include <stdlib.h>
#include <stdint.h>

/* =========================================
 * 1. Compute Engine Initialization
 * ========================================= */

/*
 * Khoi tao Compute Engine.
 *
 * Tat ca counters duoc dua ve 0.
 */
void compute_init(ComputeEngine *engine)
{
    if (engine == NULL) {
        return;
    }

    engine->stats.compute_calls = 0;

    engine->stats.operations.mul_count = 0;
    engine->stats.operations.add_count = 0;
    engine->stats.operations.cmp_count = 0;
}


/*
 * Reset tat ca thong ke.
 */
void compute_reset_stats(ComputeEngine *engine)
{
    if (engine == NULL) {
        return;
    }

    engine->stats.compute_calls = 0;

    engine->stats.operations.mul_count = 0;
    engine->stats.operations.add_count = 0;
    engine->stats.operations.cmp_count = 0;
}


/* =========================================
 * 2. Statistics API
 * ========================================= */

/*
 * Lay thong ke hien tai cua Compute Engine.
 */
ComputeStatus compute_get_stats(
    const ComputeEngine *engine,
    ComputeStats *stats)
{
    if (engine == NULL || stats == NULL) {
        return COMPUTE_ERR_NULL;
    }

    *stats = engine->stats;

    return COMPUTE_OK;
}


/*
 * Tinh tong so phep toan so hoc.
 *
 * Total = MUL + ADD
 *
 * CMP khong duoc tinh vao arithmetic operations.
 */
uint64_t compute_total_arithmetic_ops(
    const ComputeEngine *engine)
{
    if (engine == NULL) {
        return 0;
    }

    return engine->stats.operations.mul_count
         + engine->stats.operations.add_count;
}


/* =========================================
 * 3. Operation Counter API
 * ========================================= */

/*
 * Dem so phep nhan.
 */
void compute_count_mul(
    ComputeEngine *engine,
    uint64_t count)
{
    if (engine == NULL) {
        return;
    }

    engine->stats.operations.mul_count += count;
}


/*
 * Dem so phep cong.
 */
void compute_count_add(
    ComputeEngine *engine,
    uint64_t count)
{
    if (engine == NULL) {
        return;
    }

    engine->stats.operations.add_count += count;
}


/*
 * Dem so phep so sanh.
 */
void compute_count_cmp(
    ComputeEngine *engine,
    uint64_t count)
{
    if (engine == NULL) {
        return;
    }

    engine->stats.operations.cmp_count += count;
}


/* =========================================
 * 4. Tensor Validation
 * ========================================= */

/*
 * Kiem tra Tensor co phu hop voi Compute Engine.
 *
 * Dieu kien:
 * - Tensor khong NULL.
 * - Tensor hop le.
 * - Data khong NULL.
 * - So phan tu lon hon 0.
 * - Dtype la INT8 hoac FLOAT32.
 */
static int compute_validate_tensor(const Tensor *tensor)
{
    if (tensor == NULL) {
        return 0;
    }

    if (!tensor_is_valid(tensor)) {
        return 0;
    }

    if (tensor->data == NULL) {
        return 0;
    }

    if (tensor->num_elements == 0) {
        return 0;
    }

    if (tensor->dtype != TENSOR_INT8 &&
        tensor->dtype != TENSOR_FLOAT32) {
        return 0;
    }

    return 1;
}


/* =========================================
 * 5. Dot Product
 * ========================================= */

/*
 * Thuc hien dot product giua hai Tensor.
 *
 * output = sum(input[i] * weight[i])
 *
 * Ho tro:
 * - TENSOR_INT8
 * - TENSOR_FLOAT32
 *
 * Output:
 * - TENSOR_FLOAT32
 * - ndim = 1
 * - shape = [1]
 *
 * Operation count:
 * - MUL = N
 * - ADD = N - 1
 *
 * Compute calls chi tang khi da validation
 * va cap phat output thanh cong, truoc khi tinh.
 */
ComputeStatus compute_dot_product(
    ComputeEngine *engine,
    const Tensor *input,
    const Tensor *weight,
    Tensor **output)
{
    Tensor *result;
    int output_shape[1] = {1};

    size_t i;
    size_t num_elements;

    float sum = 0.0f;

    /* -------------------------------------
     * 5.1. Check pointers
     * ------------------------------------- */

    if (engine == NULL ||
        input == NULL ||
        weight == NULL ||
        output == NULL) {
        return COMPUTE_ERR_NULL;
    }

    *output = NULL;


    /* -------------------------------------
     * 5.2. Validate input tensors
     * ------------------------------------- */

    if (!compute_validate_tensor(input)) {
        return COMPUTE_ERR_INVALID_INPUT;
    }

    if (!compute_validate_tensor(weight)) {
        return COMPUTE_ERR_INVALID_WEIGHT;
    }


    /* -------------------------------------
     * 5.3. Check tensor shapes
     * ------------------------------------- */

    if (input->num_elements != weight->num_elements) {
        return COMPUTE_ERR_SHAPE_MISMATCH;
    }


    /* -------------------------------------
     * 5.4. Check data types
     * ------------------------------------- */

    if (input->dtype != weight->dtype) {
        return COMPUTE_ERR_DTYPE;
    }

    num_elements = input->num_elements;


    /* -------------------------------------
     * 5.5. Allocate output tensor
     * ------------------------------------- */

    result = tensor_create(
        1,
        output_shape,
        TENSOR_FLOAT32
    );

    if (result == NULL) {
        return COMPUTE_ERR_ALLOCATION;
    }


    /* -------------------------------------
     * 5.6. Start compute
     * ------------------------------------- */

    engine->stats.compute_calls++;


    /* -------------------------------------
     * 5.7. INT8 Dot Product
     * ------------------------------------- */

    if (input->dtype == TENSOR_INT8) {

        const int8_t *input_data =
            (const int8_t *)input->data;

        const int8_t *weight_data =
            (const int8_t *)weight->data;

        for (i = 0; i < num_elements; i++) {

            float product =
                (float)input_data[i] *
                (float)weight_data[i];

            /* Moi phan tu co mot phep nhan */
            compute_count_mul(engine, 1);

            if (i == 0) {
                sum = product;
            }
            else {
                sum += product;

                /* Moi phep cong tich luy +1 */
                compute_count_add(engine, 1);
            }
        }
    }


    /* -------------------------------------
     * 5.8. FLOAT32 Dot Product
     * ------------------------------------- */

    else if (input->dtype == TENSOR_FLOAT32) {

        const float *input_data =
            (const float *)input->data;

        const float *weight_data =
            (const float *)weight->data;

        for (i = 0; i < num_elements; i++) {

            float product =
                input_data[i] * weight_data[i];

            /* Moi phan tu co mot phep nhan */
            compute_count_mul(engine, 1);

            if (i == 0) {
                sum = product;
            }
            else {
                sum += product;

                /* Moi phep cong tich luy +1 */
                compute_count_add(engine, 1);
            }
        }
    }

    else {
        tensor_free(result);
        engine->stats.compute_calls--;

        return COMPUTE_ERR_DTYPE;
    }


    /* -------------------------------------
     * 5.9. Store output
     * ------------------------------------- */

    ((float *)result->data)[0] = sum;

    *output = result;

    return COMPUTE_OK;
}
