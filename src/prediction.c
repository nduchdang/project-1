#include "prediction.h"

#include "ranc_status.h"
#include "tensor.h"

/*
 * Prediction Pipeline
 *
 * 1. OutputCollector -> Tensor FLOAT32
 * 2. Tensor -> AdditivePooling scores
 * 3. Scores -> Argmax prediction
 */

int prediction_from_output_collector(
    const output_collector *collector,
    const ranc_model_meta *meta,
    float *scores,
    uint32_t *prediction)
{
    Tensor *output_tensor = NULL;
    int rc;

    /* Kiem tra tham so dau vao. */
    if (collector == NULL ||
        meta == NULL ||
        scores == NULL ||
        prediction == NULL) {
        return RANC_ERR_ARG;
    }

    /*
     * STEP 1:
     * Chuyen spike counts thanh Tensor FLOAT32.
     */
    rc = output_collector_to_tensor(
        collector,
        &output_tensor
    );

    if (rc != RANC_OK) {
        return rc;
    }

    /*
     * STEP 2:
     * Tinh score cho tung class bang AdditivePooling.
     */
    rc = additive_pooling_compute(
        output_tensor,
        meta,
        scores
    );

    /* Khong can giu Tensor sau khi pooling. */
    tensor_free(output_tensor);
    output_tensor = NULL;

    if (rc != RANC_OK) {
        return rc;
    }

    /*
     * STEP 3:
     * Chon class co score lon nhat.
     */
    rc = additive_pooling_predict(
        scores,
        meta->num_classes,
        prediction
    );

    return rc;
}