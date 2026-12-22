
#include "compute.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* =========================================
 * 1. Internal helpers
 * ========================================= */

static int compute_reserve_record(
    ComputeEngine *engine
)
{
    ComputeCallRecord *new_records;
    size_t new_capacity;

    if (engine->record_count < engine->record_capacity) {
        return 1;
    }

    if (engine->record_capacity == 0) {
        new_capacity = 16;
    } else {
        if (engine->record_capacity > SIZE_MAX / 2) {
            return 0;
        }

        new_capacity = engine->record_capacity * 2;
    }

    if (new_capacity > SIZE_MAX / sizeof(ComputeCallRecord)) {
        return 0;
    }

    new_records = (ComputeCallRecord *)realloc(
        engine->records,
        new_capacity * sizeof(ComputeCallRecord)
    );

    if (new_records == NULL) {
        return 0;
    }

    engine->records = new_records;
    engine->record_capacity = new_capacity;

    return 1;
}

/* =========================================
 * 2. Initialization and lifecycle
 * ========================================= */

void compute_init(ComputeEngine *engine)
{
    if (engine == NULL) {
        return;
    }

    memset(engine, 0, sizeof(*engine));
    engine->next_call_id = 1;
}

void compute_reset_stats(ComputeEngine *engine)
{
    if (engine == NULL) {
        return;
    }

    memset(&engine->stats, 0, sizeof(engine->stats));

    engine->record_count = 0;
    engine->next_call_id = 1;
}

void compute_free(ComputeEngine *engine)
{
    if (engine == NULL) {
        return;
    }

    free(engine->records);

    memset(engine, 0, sizeof(*engine));
}

/* =========================================
 * 3. Global statistics API
 * ========================================= */

ComputeStatus compute_get_stats(
    const ComputeEngine *engine,
    ComputeStats *stats
)
{
    if (engine == NULL || stats == NULL) {
        return COMPUTE_ERR_NULL;
    }

    *stats = engine->stats;

    return COMPUTE_OK;
}

uint64_t compute_total_arithmetic_ops(
    const ComputeEngine *engine
)
{
    if (engine == NULL) {
        return 0;
    }

    return engine->stats.operations.mul_count
         + engine->stats.operations.add_count;
}

/* =========================================
 * 4. Record one successful compute call
 * ========================================= */

ComputeStatus compute_record_operations(
    ComputeEngine *engine,
    uint32_t layer_id,
    uint64_t mul_count,
    uint64_t add_count,
    uint64_t cmp_count
)
{
    ComputeCallRecord *record;

    if (engine == NULL) {
        return COMPUTE_ERR_NULL;
    }

    if (engine->next_call_id == 0 ||
        engine->stats.compute_calls == UINT64_MAX ||
        engine->stats.operations.mul_count > UINT64_MAX - mul_count ||
        engine->stats.operations.add_count > UINT64_MAX - add_count ||
        engine->stats.operations.cmp_count > UINT64_MAX - cmp_count) {
        return COMPUTE_ERR_INVALID_INPUT;
    }

    /*
     * Reserve memory before modifying counters.
     * Allocation failure means no record and no counter update.
     */
    if (!compute_reserve_record(engine)) {
        return COMPUTE_ERR_ALLOCATION;
    }

    record = &engine->records[engine->record_count];

    record->call_id = engine->next_call_id;
    record->layer_id = layer_id;

    record->operations.mul_count = mul_count;
    record->operations.add_count = add_count;
    record->operations.cmp_count = cmp_count;

    engine->record_count++;
    engine->next_call_id++;

    engine->stats.compute_calls++;

    engine->stats.operations.mul_count += mul_count;
    engine->stats.operations.add_count += add_count;
    engine->stats.operations.cmp_count += cmp_count;

    return COMPUTE_OK;
}

/* =========================================
 * 5. Per-call statistics
 * ========================================= */

ComputeStatus compute_get_call_record(
    const ComputeEngine *engine,
    uint64_t call_id,
    ComputeCallRecord *record
)
{
    size_t i;

    if (engine == NULL || record == NULL) {
        return COMPUTE_ERR_NULL;
    }

    if (call_id == 0) {
        return COMPUTE_ERR_INVALID_INPUT;
    }

    for (i = 0; i < engine->record_count; i++) {
        if (engine->records[i].call_id == call_id) {
            *record = engine->records[i];
            return COMPUTE_OK;
        }
    }

    return COMPUTE_ERR_INVALID_INPUT;
}

/* =========================================
 * 6. Per-layer statistics
 * ========================================= */

ComputeStatus compute_get_layer_stats(
    const ComputeEngine *engine,
    uint32_t layer_id,
    ComputeLayerStats *stats
)
{
    size_t i;

    if (engine == NULL || stats == NULL) {
        return COMPUTE_ERR_NULL;
    }

    memset(stats, 0, sizeof(*stats));
    stats->layer_id = layer_id;

    for (i = 0; i < engine->record_count; i++) {
        const ComputeCallRecord *record = &engine->records[i];

        if (record->layer_id != layer_id) {
            continue;
        }

        if (stats->compute_calls == UINT64_MAX ||
            stats->operations.mul_count >
                UINT64_MAX - record->operations.mul_count ||
            stats->operations.add_count >
                UINT64_MAX - record->operations.add_count ||
            stats->operations.cmp_count >
                UINT64_MAX - record->operations.cmp_count) {
            return COMPUTE_ERR_INVALID_INPUT;
        }

        stats->compute_calls++;

        stats->operations.mul_count +=
            record->operations.mul_count;

        stats->operations.add_count +=
            record->operations.add_count;

        stats->operations.cmp_count +=
            record->operations.cmp_count;
    }

    return COMPUTE_OK;
}

/* =========================================
 * 7. Operation Counter API
 * ========================================= */

/*
 * Cac ham nay chi cong global counter.
 * Chung khong tao compute call record.
 */
void compute_count_mul(
    ComputeEngine *engine,
    uint64_t count
)
{
    if (engine == NULL) {
        return;
    }

    engine->stats.operations.mul_count += count;
}

void compute_count_add(
    ComputeEngine *engine,
    uint64_t count
)
{
    if (engine == NULL) {
        return;
    }

    engine->stats.operations.add_count += count;
}

void compute_count_cmp(
    ComputeEngine *engine,
    uint64_t count
)
{
    if (engine == NULL) {
        return;
    }

    engine->stats.operations.cmp_count += count;
}

/* =========================================
 * 8. Tensor Validation
 * ========================================= */

static int compute_validate_tensor(const Tensor *tensor)
{
    if (tensor == NULL) {
        return 0;
    }

    if (!tensor_is_valid(tensor)) {
        return 0;
    }

    if (tensor->data == NULL || tensor->num_elements == 0) {
        return 0;
    }

    if (tensor->dtype != TENSOR_INT8 &&
        tensor->dtype != TENSOR_FLOAT32) {
        return 0;
    }

    return 1;
}

/* =========================================
 * 9. Dot Product with layer ID
 * ========================================= */

ComputeStatus compute_dot_product_ex(
    ComputeEngine *engine,
    uint32_t layer_id,
    const Tensor *input,
    const Tensor *weight,
    Tensor **output
)
{
    Tensor *result;
    int output_shape[1] = {1};

    size_t i;
    size_t num_elements;

    float sum = 0.0f;

    uint64_t mul_count;
    uint64_t add_count;
    ComputeStatus record_status;

    if (engine == NULL ||
        input == NULL ||
        weight == NULL ||
        output == NULL) {
        return COMPUTE_ERR_NULL;
    }

    *output = NULL;

    if (!compute_validate_tensor(input)) {
        return COMPUTE_ERR_INVALID_INPUT;
    }

    if (!compute_validate_tensor(weight)) {
        return COMPUTE_ERR_INVALID_WEIGHT;
    }

    if (input->num_elements != weight->num_elements) {
        return COMPUTE_ERR_SHAPE_MISMATCH;
    }

    if (input->dtype != weight->dtype) {
        return COMPUTE_ERR_DTYPE;
    }

    num_elements = input->num_elements;

    if (num_elements > UINT64_MAX) {
        return COMPUTE_ERR_INVALID_INPUT;
    }

    result = tensor_create(1, output_shape, TENSOR_FLOAT32);

    if (result == NULL) {
        return COMPUTE_ERR_ALLOCATION;
    }

    /* =====================================
     * INT8 Dot Product
     * ===================================== */

    if (input->dtype == TENSOR_INT8) {
        const int8_t *input_data = (const int8_t *)input->data;
        const int8_t *weight_data = (const int8_t *)weight->data;

        for (i = 0; i < num_elements; i++) {
            float product =
                (float)input_data[i] * (float)weight_data[i];

            if (i == 0) {
                sum = product;
            } else {
                sum += product;
            }
        }
    }

    /* =====================================
     * FLOAT32 Dot Product
     * ===================================== */

    else if (input->dtype == TENSOR_FLOAT32) {
        const float *input_data = (const float *)input->data;
        const float *weight_data = (const float *)weight->data;

        for (i = 0; i < num_elements; i++) {
            float product = input_data[i] * weight_data[i];

            if (i == 0) {
                sum = product;
            } else {
                sum += product;
            }
        }
    }

    else {
        tensor_free(result);
        return COMPUTE_ERR_DTYPE;
    }

    ((float *)result->data)[0] = sum;

    /*
     * N elements:
     * MUL = N
     * ADD = N - 1
     * CMP = 0
     *
     * Record exactly once after successful calculation.
     */
    mul_count = (uint64_t)num_elements;
    add_count = (uint64_t)(num_elements - 1);

    record_status = compute_record_operations(
        engine,
        layer_id,
        mul_count,
        add_count,
        0
    );

    if (record_status != COMPUTE_OK) {
        tensor_free(result);
        return record_status;
    }

    *output = result;

    return COMPUTE_OK;
}

/* =========================================
 * 10. Backward-compatible Dot Product
 * ========================================= */

ComputeStatus compute_dot_product(
    ComputeEngine *engine,
    const Tensor *input,
    const Tensor *weight,
    Tensor **output
)
{
    return compute_dot_product_ex(
        engine,
        0,
        input,
        weight,
        output
    );
}
