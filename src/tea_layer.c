
#include "tea_layer.h"

#include <math.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

/* =========================================================
 * 1. INTERNAL HELPER FUNCTIONS
 * ========================================================= */

/*
 * Read one Tensor element as float.
 * Supports INT8 and FLOAT32.
 */
static float tea_get_value(const Tensor *tensor, size_t index)
{
    if (tensor->dtype == TENSOR_INT8)
    {
        const int8_t *data = (const int8_t *)tensor->data;
        return (float)data[index];
    }

    const float *data = (const float *)tensor->data;
    return data[index];
}


/*
 * Write one float value into a Tensor.
 */
static void tea_set_value(Tensor *tensor,
                          size_t index,
                          float value)
{
    if (tensor->dtype == TENSOR_INT8)
    {
        int8_t *data = (int8_t *)tensor->data;

        if (value > 127.0f)
            value = 127.0f;

        if (value < -128.0f)
            value = -128.0f;

        data[index] = (int8_t)value;
    }
    else
    {
        float *data = (float *)tensor->data;
        data[index] = value;
    }
}


/*
 * Validate supported Tensor data types.
 */
static int tea_dtype_supported(TensorDType dtype)
{
    return dtype == TENSOR_INT8 ||
           dtype == TENSOR_FLOAT32;
}


/*
 * Check whether two Tensors have the same shape.
 */
static int tea_same_shape(const Tensor *a,
                          const Tensor *b)
{
    if (a == NULL || b == NULL)
        return 0;

    if (a->ndim != b->ndim)
        return 0;

    for (int i = 0; i < a->ndim; i++)
    {
        if (a->shape[i] != b->shape[i])
            return 0;
    }

    return 1;
}


/*
 * TensorFlow-compatible rounding:
 *
 * Round to nearest integer.
 * Exact halfway cases use round half to even.
 *
 * Examples:
 * 0.5  -> 0
 * 1.5  -> 2
 * 2.5  -> 2
 * -0.5 -> 0
 * -1.5 -> -2
 * -2.5 -> -2
 */
static float tea_round_even(float value)
{
    if (!isfinite(value))
        return value;

    float lower = floorf(value);
    float fraction = value - lower;

    if (fraction < 0.5f)
        return lower;

    if (fraction > 0.5f)
        return lower + 1.0f;

    /* Exact halfway case. */
    if (fmodf(fabsf(lower), 2.0f) == 0.0f)
        return lower;

    return lower + 1.0f;
}


/*
 * Create a Tensor with the same shape as source,
 * but with a specified data type.
 */
static Tensor *tea_create_like(const Tensor *source,
                               TensorDType dtype)
{
    if (source == NULL)
        return NULL;

    return tensor_create(
        source->ndim,
        source->shape,
        dtype
    );
}


/* =========================================================
 * 2. CONFIGURATION
 * ========================================================= */

TeaStatus tea_layer_config_init(TeaLayerConfig *config)
{
    if (config == NULL)
        return TEA_ERROR_NULL_POINTER;

    config->input_size = 0;
    config->output_size = 0;

    config->use_bias = 1;

    /*
     * Retained for compatibility with the initial header.
     * Actual rounding follows TensorFlow round semantics.
     */
    config->input_threshold = 0.5f;
    config->connection_threshold = 0.5f;
    config->output_threshold = 0.0f;

    config->connection_min = 0.0f;
    config->connection_max = 1.0f;

    return TEA_SUCCESS;
}


/* =========================================================
 * 3. LAYER VALIDATION
 * ========================================================= */

TeaStatus tea_layer_validate(const TeaLayer *layer)
{
    if (layer == NULL)
        return TEA_ERROR_NULL_POINTER;

    if (!layer->initialized)
        return TEA_ERROR_INVALID_LAYER;

    if (layer->config.input_size == 0 ||
        layer->config.output_size == 0)
    {
        return TEA_ERROR_INVALID_LAYER;
    }

    if (!tensor_is_valid(layer->weights))
        return TEA_ERROR_INVALID_LAYER;

    if (layer->weights->ndim != 2)
        return TEA_ERROR_INVALID_SHAPE;

    if ((size_t)layer->weights->shape[0] !=
        layer->config.input_size)
    {
        return TEA_ERROR_INVALID_SHAPE;
    }

    if ((size_t)layer->weights->shape[1] !=
        layer->config.output_size)
    {
        return TEA_ERROR_INVALID_SHAPE;
    }

    if (!tea_dtype_supported(layer->weights->dtype))
        return TEA_ERROR_INVALID_DTYPE;

    if (layer->config.use_bias)
    {
        if (!tensor_is_valid(layer->bias))
            return TEA_ERROR_INVALID_LAYER;

        if (layer->bias->ndim != 1)
            return TEA_ERROR_INVALID_SHAPE;

        if ((size_t)layer->bias->shape[0] !=
            layer->config.output_size)
        {
            return TEA_ERROR_INVALID_SHAPE;
        }

        if (!tea_dtype_supported(layer->bias->dtype))
            return TEA_ERROR_INVALID_DTYPE;
    }
    else if (layer->bias != NULL)
    {
        return TEA_ERROR_INVALID_LAYER;
    }

    return TEA_SUCCESS;
}


/* =========================================================
 * 4. CREATE LAYER
 * ========================================================= */

TeaStatus tea_layer_create(
    const Tensor *weights,
    const Tensor *bias,
    const TeaLayerConfig *config,
    TeaLayer **out_layer)
{
    if (weights == NULL ||
        config == NULL ||
        out_layer == NULL)
    {
        return TEA_ERROR_NULL_POINTER;
    }

    *out_layer = NULL;

    if (!tensor_is_valid(weights))
        return TEA_ERROR_INVALID_ARGUMENT;

    if (!tea_dtype_supported(weights->dtype))
        return TEA_ERROR_INVALID_DTYPE;

    if (weights->ndim != 2)
        return TEA_ERROR_INVALID_SHAPE;

    if (config->input_size == 0 ||
        config->output_size == 0)
    {
        return TEA_ERROR_INVALID_ARGUMENT;
    }

    if (config->input_size > INT_MAX ||
        config->output_size > INT_MAX)
    {
        return TEA_ERROR_INVALID_ARGUMENT;
    }

    if (config->use_bias != 0 &&
        config->use_bias != 1)
    {
        return TEA_ERROR_INVALID_ARGUMENT;
    }

    if ((size_t)weights->shape[0] != config->input_size ||
        (size_t)weights->shape[1] != config->output_size)
    {
        return TEA_ERROR_INVALID_SHAPE;
    }

    if (!isfinite(config->connection_min) ||
        !isfinite(config->connection_max) ||
        config->connection_min > config->connection_max)
    {
        return TEA_ERROR_INVALID_ARGUMENT;
    }

    if (config->use_bias)
    {
        if (bias == NULL)
            return TEA_ERROR_NULL_POINTER;

        if (!tensor_is_valid(bias))
            return TEA_ERROR_INVALID_ARGUMENT;

        if (bias->ndim != 1 ||
            (size_t)bias->shape[0] != config->output_size)
        {
            return TEA_ERROR_INVALID_SHAPE;
        }

        if (!tea_dtype_supported(bias->dtype))
            return TEA_ERROR_INVALID_DTYPE;
    }
    else if (bias != NULL)
    {
        return TEA_ERROR_INVALID_ARGUMENT;
    }

    TeaLayer *layer = (TeaLayer *)calloc(1, sizeof(TeaLayer));

    if (layer == NULL)
        return TEA_ERROR_ALLOCATION;

    layer->config = *config;

    layer->weights = tensor_clone(weights);

    if (layer->weights == NULL)
    {
        free(layer);
        return TEA_ERROR_ALLOCATION;
    }

    if (config->use_bias)
    {
        layer->bias = tensor_clone(bias);

        if (layer->bias == NULL)
        {
            tensor_free(layer->weights);
            free(layer);

            return TEA_ERROR_ALLOCATION;
        }
    }

    layer->initialized = 1;

    *out_layer = layer;

    return TEA_SUCCESS;
}


/* =========================================================
 * 5. FREE LAYER
 * ========================================================= */

void tea_layer_free(TeaLayer *layer)
{
    if (layer == NULL)
        return;

    tensor_free(layer->weights);
    tensor_free(layer->bias);

    layer->weights = NULL;
    layer->bias = NULL;

    layer->initialized = 0;

    free(layer);
}


/* =========================================================
 * 6. INPUT ROUNDING
 * ========================================================= */

TeaStatus tea_round_input(
    const Tensor *input,
    float threshold,
    Tensor **output)
{
    (void)threshold;

    if (input == NULL || output == NULL)
        return TEA_ERROR_NULL_POINTER;

    *output = NULL;

    if (!tensor_is_valid(input))
        return TEA_ERROR_INVALID_ARGUMENT;

    if (!tea_dtype_supported(input->dtype))
        return TEA_ERROR_INVALID_DTYPE;

    Tensor *result = tea_create_like(input, TENSOR_INT8);

    if (result == NULL)
        return TEA_ERROR_ALLOCATION;

    for (size_t i = 0; i < input->num_elements; i++)
    {
        float value = tea_get_value(input, i);

        if (!isfinite(value))
        {
            tensor_free(result);
            return TEA_ERROR_INVALID_ARGUMENT;
        }

        float rounded = tea_round_even(value);

        tea_set_value(result, i, rounded);
    }

    *output = result;

    return TEA_SUCCESS;
}


/* =========================================================
 * 7. CONNECTION ROUNDING AND CLIPPING
 * ========================================================= */

TeaStatus tea_process_connections(
    const Tensor *connections,
    float threshold,
    float min_value,
    float max_value,
    Tensor **output)
{
    (void)threshold;

    if (connections == NULL || output == NULL)
        return TEA_ERROR_NULL_POINTER;

    *output = NULL;

    if (!tensor_is_valid(connections))
        return TEA_ERROR_INVALID_ARGUMENT;

    if (!tea_dtype_supported(connections->dtype))
        return TEA_ERROR_INVALID_DTYPE;

    if (!isfinite(min_value) ||
        !isfinite(max_value) ||
        min_value > max_value)
    {
        return TEA_ERROR_INVALID_ARGUMENT;
    }

    Tensor *result = tea_create_like(
        connections,
        TENSOR_INT8
    );

    if (result == NULL)
        return TEA_ERROR_ALLOCATION;

    for (size_t i = 0; i < connections->num_elements; i++)
    {
        float value = tea_get_value(connections, i);

        if (!isfinite(value))
        {
            tensor_free(result);
            return TEA_ERROR_INVALID_ARGUMENT;
        }

        /* Step 1: Round connection. */
        value = tea_round_even(value);

        /* Step 2: Clip connection. */
        if (value < min_value)
            value = min_value;

        if (value > max_value)
            value = max_value;

        tea_set_value(result, i, value);
    }

    *output = result;

    return TEA_SUCCESS;
}


/* =========================================================
 * 8. WEIGHTED CONNECTIONS
 * ========================================================= */

TeaStatus tea_compute_weighted_sum(
    const Tensor *weights,
    const Tensor *connections,
    Tensor **output)
{
    if (weights == NULL ||
        connections == NULL ||
        output == NULL)
    {
        return TEA_ERROR_NULL_POINTER;
    }

    *output = NULL;

    if (!tensor_is_valid(weights) ||
        !tensor_is_valid(connections))
    {
        return TEA_ERROR_INVALID_ARGUMENT;
    }

    if (!tea_dtype_supported(weights->dtype) ||
        !tea_dtype_supported(connections->dtype))
    {
        return TEA_ERROR_INVALID_DTYPE;
    }

    if (!tea_same_shape(weights, connections))
        return TEA_ERROR_INVALID_SHAPE;

    Tensor *result = tea_create_like(
        weights,
        TENSOR_FLOAT32
    );

    if (result == NULL)
        return TEA_ERROR_ALLOCATION;

    /*
     * W_eff = C' * W_s
     *
     * Element-wise multiplication.
     */
    for (size_t i = 0; i < weights->num_elements; i++)
    {
        float weight = tea_get_value(weights, i);
        float connection = tea_get_value(connections, i);

        float effective_weight = weight * connection;

        if (!isfinite(effective_weight))
        {
            tensor_free(result);
            return TEA_ERROR_INVALID_ARGUMENT;
        }

        tea_set_value(result, i, effective_weight);
    }

    *output = result;

    return TEA_SUCCESS;
}


/* =========================================================
 * 9. APPLY BIAS
 * ========================================================= */

TeaStatus tea_apply_bias(
    const Tensor *weighted_sum,
    const Tensor *bias,
    Tensor **output)
{
    if (weighted_sum == NULL ||
        bias == NULL ||
        output == NULL)
    {
        return TEA_ERROR_NULL_POINTER;
    }

    *output = NULL;

    if (!tensor_is_valid(weighted_sum) ||
        !tensor_is_valid(bias))
    {
        return TEA_ERROR_INVALID_ARGUMENT;
    }

    if (!tea_dtype_supported(weighted_sum->dtype) ||
        !tea_dtype_supported(bias->dtype))
    {
        return TEA_ERROR_INVALID_DTYPE;
    }

    if (bias->ndim != 1)
        return TEA_ERROR_INVALID_SHAPE;

    int output_size = weighted_sum->shape[weighted_sum->ndim - 1];

    if (bias->shape[0] != output_size)
        return TEA_ERROR_INVALID_SHAPE;

    Tensor *result = tea_create_like(
        weighted_sum,
        TENSOR_FLOAT32
    );

    if (result == NULL)
        return TEA_ERROR_ALLOCATION;

    for (size_t i = 0; i < weighted_sum->num_elements; i++)
    {
        size_t neuron_index = i % (size_t)output_size;

        float sum = tea_get_value(weighted_sum, i);
        float bias_value = tea_get_value(bias, neuron_index);

        if (!isfinite(sum) || !isfinite(bias_value))
        {
            tensor_free(result);
            return TEA_ERROR_INVALID_ARGUMENT;
        }

        /* TensorFlow-compatible bias rounding. */
        bias_value = tea_round_even(bias_value);

        tea_set_value(result, i, sum + bias_value);
    }

    *output = result;

    return TEA_SUCCESS;
}


/* =========================================================
 * 10. INFERENCE OUTPUT
 * ========================================================= */

TeaStatus tea_inference_output(
    const Tensor *input,
    float threshold,
    Tensor **output)
{
    (void)threshold;

    if (input == NULL || output == NULL)
        return TEA_ERROR_NULL_POINTER;

    *output = NULL;

    if (!tensor_is_valid(input))
        return TEA_ERROR_INVALID_ARGUMENT;

    if (!tea_dtype_supported(input->dtype))
        return TEA_ERROR_INVALID_DTYPE;

    Tensor *result = tea_create_like(
        input,
        TENSOR_FLOAT32
    );

    if (result == NULL)
        return TEA_ERROR_ALLOCATION;

    for (size_t i = 0; i < input->num_elements; i++)
    {
        float value = tea_get_value(input, i);

        if (!isfinite(value))
        {
            tensor_free(result);
            return TEA_ERROR_INVALID_ARGUMENT;
        }

        /*
         * Python reference:
         *
         * greater_equal(output, 0.0)
         *
         * IMPORTANT:
         * Zero produces output 1.
         */
        float binary_output = (value >= 0.0f) ? 1.0f : 0.0f;

        tea_set_value(result, i, binary_output);
    }

    *output = result;

    return TEA_SUCCESS;
}


/* =========================================================
 * 11. COMPLETE TEA LAYER FORWARD / INFERENCE
 * ========================================================= */

TeaStatus tea_layer_forward(
    const TeaLayer *layer,
    const Tensor *input,
    const Tensor *connections,
    Tensor **output)
{
    if (layer == NULL ||
        input == NULL ||
        connections == NULL ||
        output == NULL)
    {
        return TEA_ERROR_NULL_POINTER;
    }

    *output = NULL;

    /* -----------------------------------------
     * Step 1: Validate layer.
     * ----------------------------------------- */

    TeaStatus status = tea_layer_validate(layer);

    if (status != TEA_SUCCESS)
        return status;

    if (!tensor_is_valid(input) ||
        !tensor_is_valid(connections))
    {
        return TEA_ERROR_INVALID_ARGUMENT;
    }

    if (!tea_dtype_supported(input->dtype) ||
        !tea_dtype_supported(connections->dtype))
    {
        return TEA_ERROR_INVALID_DTYPE;
    }

    /*
     * Input shape:
     * [batch_size, input_size]
     *
     * Connections shape:
     * [input_size, output_size]
     *
     * Weights shape:
     * [input_size, output_size]
     */
    if (input->ndim != 2 ||
        connections->ndim != 2)
    {
        return TEA_ERROR_INVALID_SHAPE;
    }

    size_t batch_size = (size_t)input->shape[0];
    size_t input_size = (size_t)input->shape[1];
    size_t output_size = layer->config.output_size;

    if (batch_size == 0 ||
        input_size != layer->config.input_size)
    {
        return TEA_ERROR_INVALID_SHAPE;
    }

    if ((size_t)connections->shape[0] != input_size ||
        (size_t)connections->shape[1] != output_size)
    {
        return TEA_ERROR_INVALID_SHAPE;
    }

    if (!tea_same_shape(layer->weights, connections))
        return TEA_ERROR_INVALID_SHAPE;

    /* -----------------------------------------
     * Temporary Tensors.
     * ----------------------------------------- */

    Tensor *rounded_input = NULL;
    Tensor *processed_connections = NULL;
    Tensor *effective_weights = NULL;
    Tensor *weighted_sum = NULL;
    Tensor *biased_sum = NULL;
    Tensor *final_output = NULL;

    /* -----------------------------------------
     * Step 2: Round input.
     *
     * X' = round(X)
     * ----------------------------------------- */

    status = tea_round_input(
        input,
        layer->config.input_threshold,
        &rounded_input
    );

    if (status != TEA_SUCCESS)
        goto cleanup;

    /* -----------------------------------------
     * Step 3: Process connections.
     *
     * C' = clip(round(C), 0, 1)
     * ----------------------------------------- */

    status = tea_process_connections(
        connections,
        layer->config.connection_threshold,
        layer->config.connection_min,
        layer->config.connection_max,
        &processed_connections
    );

    if (status != TEA_SUCCESS)
        goto cleanup;

    /* -----------------------------------------
     * Step 4: Element-wise multiplication.
     *
     * W_eff = C' * W_s
     * ----------------------------------------- */

    status = tea_compute_weighted_sum(
        layer->weights,
        processed_connections,
        &effective_weights
    );

    if (status != TEA_SUCCESS)
        goto cleanup;

    /* -----------------------------------------
     * Step 5: Matrix multiplication.
     *
     * Z = X' * W_eff
     *
     * [B, I] * [I, U] = [B, U]
     * ----------------------------------------- */

    {
        int output_shape[2] = {
            (int)batch_size,
            (int)output_size
        };

        weighted_sum = tensor_zeros(
            2,
            output_shape,
            TENSOR_FLOAT32
        );

        if (weighted_sum == NULL)
        {
            status = TEA_ERROR_ALLOCATION;
            goto cleanup;
        }

        for (size_t b = 0; b < batch_size; b++)
        {
            for (size_t j = 0; j < output_size; j++)
            {
                float sum = 0.0f;

                for (size_t i = 0; i < input_size; i++)
                {
                    size_t input_index = b * input_size + i;

                    size_t weight_index = i * output_size + j;

                    float x = tea_get_value(
                        rounded_input,
                        input_index
                    );

                    float weight = tea_get_value(
                        effective_weights,
                        weight_index
                    );

                    sum += x * weight;
                }

                if (!isfinite(sum))
                {
                    status = TEA_ERROR_INVALID_ARGUMENT;
                    goto cleanup;
                }

                size_t output_index = b * output_size + j;

                tea_set_value(
                    weighted_sum,
                    output_index,
                    sum
                );
            }
        }
    }

    /* -----------------------------------------
     * Step 6: Apply bias if enabled.
     *
     * Z = Z + round(B)
     * ----------------------------------------- */

    if (layer->config.use_bias)
    {
        status = tea_apply_bias(
            weighted_sum,
            layer->bias,
            &biased_sum
        );

        if (status != TEA_SUCCESS)
            goto cleanup;
    }

    /* -----------------------------------------
     * Step 7: Inference threshold.
     *
     * Y = (Z >= 0) ? 1 : 0
     * ----------------------------------------- */

    status = tea_inference_output(
        layer->config.use_bias ? biased_sum : weighted_sum,
        0.0f,
        &final_output
    );

    if (status != TEA_SUCCESS)
        goto cleanup;

    *output = final_output;
    final_output = NULL;

    status = TEA_SUCCESS;

cleanup:

    tensor_free(rounded_input);
    tensor_free(processed_connections);
    tensor_free(effective_weights);
    tensor_free(weighted_sum);
    tensor_free(biased_sum);
    tensor_free(final_output);

    return status;
}


/* =========================================================
 * 12. ERROR MESSAGES
 * ========================================================= */

const char *tea_status_string(TeaStatus status)
{
    switch (status)
    {
        case TEA_SUCCESS:
            return "Success";

        case TEA_ERROR_NULL_POINTER:
            return "Null pointer";

        case TEA_ERROR_INVALID_ARGUMENT:
            return "Invalid argument";

        case TEA_ERROR_INVALID_SHAPE:
            return "Invalid Tensor shape";

        case TEA_ERROR_INVALID_DTYPE:
            return "Unsupported Tensor data type";

        case TEA_ERROR_ALLOCATION:
            return "Memory allocation failed";

        case TEA_ERROR_INVALID_LAYER:
            return "Invalid TeaLayer";

        default:
            return "Unknown TeaLayer error";
    }
}
