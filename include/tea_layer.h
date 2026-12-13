
#ifndef TEA_LAYER_H
#define TEA_LAYER_H

#include <stddef.h>
#include <stdint.h>

#include "tensor.h"

/*
 * TeaLayer
 * -------
 * Header for TeaLayer forward / inference implementation.
 *
 * Tensor data types:
 * - TENSOR_INT8
 * - TENSOR_FLOAT32
 *
 * Tensor dimensions are limited by tensor.h.
 */

/* =========================================================
 * 1. STATUS CODES
 * ========================================================= */

typedef enum {
    TEA_SUCCESS = 0,
    TEA_ERROR_NULL_POINTER,
    TEA_ERROR_INVALID_ARGUMENT,
    TEA_ERROR_INVALID_SHAPE,
    TEA_ERROR_INVALID_DTYPE,
    TEA_ERROR_ALLOCATION,
    TEA_ERROR_INVALID_LAYER
} TeaStatus;


/* =========================================================
 * 2. TEA LAYER CONFIGURATION
 * ========================================================= */

typedef struct {
    /*
     * Number of input features.
     */
    size_t input_size;

    /*
     * Number of output neurons.
     */
    size_t output_size;

    /*
     * Enable or disable bias processing.
     *
     * 1 = enabled
     * 0 = disabled
     */
    int use_bias;

    /*
     * Thresholds used by processing stages.
     *
     * Their exact comparison and rounding semantics
     * must follow the Python reference implementation.
     */
    float input_threshold;
    float connection_threshold;
    float output_threshold;

    /*
     * Connection clipping limits.
     */
    float connection_min;
    float connection_max;

} TeaLayerConfig;


/* =========================================================
 * 3. TEA LAYER STRUCTURE
 * ========================================================= */

typedef struct {
    /*
     * Layer configuration.
     */
    TeaLayerConfig config;

    /*
     * Static weights.
     *
     * Expected shape:
     * [output_size, input_size]
     */
    Tensor *weights;

    /*
     * Bias values.
     *
     * Expected shape:
     * [output_size]
     *
     * May be NULL when bias is disabled.
     */
    Tensor *bias;

    /*
     * Indicates whether the layer is initialized.
     */
    int initialized;

} TeaLayer;


/* =========================================================
 * 4. CONFIGURATION FUNCTIONS
 * ========================================================= */

/*
 * Initialize TeaLayer configuration with default values.
 *
 * Note:
 * Default numerical values are placeholders until they
 * are verified against the Python reference.
 */
TeaStatus tea_layer_config_init(
    TeaLayerConfig *config
);


/* =========================================================
 * 5. LAYER LIFECYCLE
 * ========================================================= */

/*
 * Create a TeaLayer.
 *
 * The layer takes its own copies of weights and bias.
 *
 * weights:
 *     Tensor with shape [output_size, input_size]
 *
 * bias:
 *     Tensor with shape [output_size], or NULL if disabled.
 *
 * config:
 *     Layer configuration.
 *
 * out_layer:
 *     Receives the newly allocated layer.
 */
TeaStatus tea_layer_create(
    const Tensor *weights,
    const Tensor *bias,
    const TeaLayerConfig *config,
    TeaLayer **out_layer
);


/*
 * Release all memory owned by a TeaLayer.
 */
void tea_layer_free(
    TeaLayer *layer
);


/*
 * Validate a TeaLayer.
 */
TeaStatus tea_layer_validate(
    const TeaLayer *layer
);


/* =========================================================
 * 6. INPUT PROCESSING
 * ========================================================= */

/*
 * Convert input values into binary values
 * according to the reference rounding rule.
 *
 * input:
 *     Input Tensor.
 *
 * threshold:
 *     Input rounding threshold.
 *
 * output:
 *     Newly allocated binary Tensor (INT8).
 */
TeaStatus tea_round_input(
    const Tensor *input,
    float threshold,
    Tensor **output
);


/* =========================================================
 * 7. CONNECTION PROCESSING
 * ========================================================= */

/*
 * Process connection values.
 *
 * Processing includes rounding and clipping.
 * The exact order must match the Python reference.
 *
 * connections:
 *     Input connection Tensor.
 *
 * threshold:
 *     Connection rounding threshold.
 *
 * min_value / max_value:
 *     Clipping limits.
 *
 * output:
 *     Newly allocated processed Tensor.
 */
TeaStatus tea_process_connections(
    const Tensor *connections,
    float threshold,
    float min_value,
    float max_value,
    Tensor **output
);


/* =========================================================
 * 8. WEIGHTED SUM
 * ========================================================= */

/*
 * Multiply static weights by processed connections
 * and calculate the weighted sum.
 *
 * weights:
 *     Weight Tensor.
 *
 * connections:
 *     Processed connection Tensor.
 *
 * output:
 *     Newly allocated weighted-sum Tensor.
 *
 * The exact supported shapes and reduction dimensions
 * must be consistent with the Python reference.
 */
TeaStatus tea_compute_weighted_sum(
    const Tensor *weights,
    const Tensor *connections,
    Tensor **output
);


/* =========================================================
 * 9. BIAS PROCESSING
 * ========================================================= */

/*
 * Apply bias to weighted-sum values.
 *
 * weighted_sum:
 *     Weighted-sum Tensor.
 *
 * bias:
 *     Bias Tensor.
 *
 * output:
 *     Newly allocated result Tensor.
 */
TeaStatus tea_apply_bias(
    const Tensor *weighted_sum,
    const Tensor *bias,
    Tensor **output
);


/* =========================================================
 * 10. INFERENCE OUTPUT
 * ========================================================= */

/*
 * Apply inference threshold and convert results
 * into binary output values.
 *
 * input:
 *     Weighted-sum or bias-adjusted Tensor.
 *
 * threshold:
 *     Output threshold.
 *
 * output:
 *     Newly allocated binary INT8 Tensor.
 */
TeaStatus tea_inference_output(
    const Tensor *input,
    float threshold,
    Tensor **output
);


/* =========================================================
 * 11. COMPLETE FORWARD PASS
 * ========================================================= */

/*
 * Execute the complete TeaLayer inference pipeline.
 *
 * input:
 *     Input Tensor.
 *
 * output:
 *     Newly allocated binary output Tensor.
 *
 * The implementation must follow the exact Python
 * reference processing order.
 */
TeaStatus tea_layer_forward(
    const TeaLayer *layer,
    const Tensor *input,
    const Tensor *connections,
    Tensor **output
);


/* =========================================================
 * 12. ERROR HANDLING
 * ========================================================= */

/*
 * Convert TeaStatus into a readable error message.
 */
const char *tea_status_string(
    TeaStatus status
);

#endif /* TEA_LAYER_H */
