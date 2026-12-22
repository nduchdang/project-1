
#include "compute_wrapper.h"

#include <stdint.h>

/* =========================================
 * 1. TeaStatus Mapping
 * ========================================= */

static ComputeStatus compute_map_tea_status(TeaStatus status)
{
    switch (status) {
        case TEA_SUCCESS:
            return COMPUTE_OK;

        case TEA_ERROR_NULL_POINTER:
            return COMPUTE_ERR_NULL;

        case TEA_ERROR_ALLOCATION:
            return COMPUTE_ERR_ALLOCATION;

        case TEA_ERROR_INVALID_DTYPE:
            return COMPUTE_ERR_DTYPE;

        case TEA_ERROR_INVALID_SHAPE:
            return COMPUTE_ERR_SHAPE_MISMATCH;

        case TEA_ERROR_INVALID_ARGUMENT:
        case TEA_ERROR_INVALID_LAYER:
        default:
            return COMPUTE_ERR_INVALID_INPUT;
    }
}

/* =========================================
 * 2. TeaLayer Execution with Layer ID
 * ========================================= */

ComputeStatus compute_run_tea_layer_ex(
    ComputeEngine *engine,
    uint32_t layer_id,
    const TeaLayer *layer,
    const Tensor *input,
    const Tensor *connections,
    Tensor **output
)
{
    TeaStatus tea_status;

    uint64_t mul_count;
    uint64_t add_count;
    uint64_t cmp_count;

    uint64_t batch_size;
    uint64_t input_size;
    uint64_t output_size;

    ComputeStatus record_status;

    if (engine == NULL ||
        layer == NULL ||
        input == NULL ||
        connections == NULL ||
        output == NULL) {
        return COMPUTE_ERR_NULL;
    }

    *output = NULL;

    if (input->ndim != 2 ||
        input->shape[0] <= 0 ||
        input->shape[1] <= 0 ||
        layer->config.output_size == 0) {
        return COMPUTE_ERR_INVALID_INPUT;
    }

    batch_size = (uint64_t)input->shape[0];
    input_size = (uint64_t)input->shape[1];
    output_size = (uint64_t)layer->config.output_size;

    /*
     * Execute TeaLayer exactly once.
     */
    tea_status = tea_layer_forward(
        layer,
        input,
        connections,
        output
    );

    if (tea_status != TEA_SUCCESS) {
        return compute_map_tea_status(tea_status);
    }

    /*
     * Operation estimates according to the existing
     * TeaLayer C implementation.
     *
     * Effective weights:
     * MUL = I * U
     *
     * Matrix multiplication:
     * MUL = B * I * U
     * ADD = B * I * U
     *
     * Bias:
     * ADD = B * U
     *
     * Connection clipping:
     * CMP = 2 * I * U
     *
     * Inference:
     * CMP = B * U
     */

    mul_count =
        (input_size * output_size) +
        (batch_size * input_size * output_size);

    add_count =
        batch_size * input_size * output_size;

    cmp_count =
        (2 * input_size * output_size) +
        (batch_size * output_size);

    if (layer->config.use_bias) {
        add_count += batch_size * output_size;
    }

    /*
     * Record exactly once after successful TeaLayer execution.
     * If recording fails, discard the output to avoid returning
     * a successful but unprofiled compute call.
     */
    record_status = compute_record_operations(
        engine,
        layer_id,
        mul_count,
        add_count,
        cmp_count
    );

    if (record_status != COMPUTE_OK) {
        tensor_free(*output);
        *output = NULL;
        return record_status;
    }

    return COMPUTE_OK;
}

/* =========================================
 * 3. Backward-compatible API
 * ========================================= */

ComputeStatus compute_run_tea_layer(
    ComputeEngine *engine,
    const TeaLayer *layer,
    const Tensor *input,
    const Tensor *connections,
    Tensor **output
)
{
    return compute_run_tea_layer_ex(
        engine,
        0,
        layer,
        input,
        connections,
        output
    );
}
