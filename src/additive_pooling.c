#include "additive_pooling.h"
#include "ranc_status.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>

/* Kiem tra metadata pooling. */
static int additive_pooling_meta_valid(
    const ranc_model_meta *meta)
{
    return meta != NULL &&
           meta->num_classes > 0 &&
           meta->pooling_step > 0 &&
           meta->num_classes == meta->pooling_step;
}

/* =========================================================
 * 1. Additive pooling
 * ========================================================= */

int additive_pooling_compute(
    const Tensor *input,
    const ranc_model_meta *meta,
    float *scores)
{
    const float *data;
    uint32_t c;
    size_t i;

    if (input == NULL || meta == NULL || scores == NULL) {
        return RANC_ERR_ARG;
    }

    if (!additive_pooling_meta_valid(meta)) {
        return RANC_ERR_RANGE;
    }

    if (!tensor_is_valid(input) ||
        input->ndim != 1 ||
        input->dtype != TENSOR_FLOAT32) {
        return RANC_ERR_ARG;
    }

    if (input->shape[0] <= 0 ||
        input->num_elements != (size_t)input->shape[0]) {
        return RANC_ERR_RANGE;
    }

    /*
     * Moi class phai co it nhat mot output neuron.
     * So output phai chia het cho pooling_step.
     */
    if (input->num_elements % meta->pooling_step != 0) {
        return RANC_ERR_RANGE;
    }

    data = (const float *)input->data;

    /* Kiem tra input truoc khi ghi ket qua. */
    for (i = 0; i < input->num_elements; i++) {
        if (!isfinite(data[i]) || data[i] < 0.0f) {
            return RANC_ERR_RANGE;
        }
    }

    for (c = 0; c < meta->num_classes; c++) {
        double sum = 0.0;

        for (i = c; i < input->num_elements;
             i += meta->pooling_step) {
            sum += (double)data[i];
        }

        if (!isfinite(sum) || sum > 3.402823466e+38) {
            return RANC_ERR_RANGE;
        }

        scores[c] = (float)sum;
    }

    return RANC_OK;
}

/* =========================================================
 * 2. Prediction (argmax)
 * ========================================================= */

int additive_pooling_predict(
    const float *scores,
    uint32_t num_classes,
    uint32_t *prediction)
{
    uint32_t c;
    uint32_t best_class = 0;
    float best_score;

    if (scores == NULL || prediction == NULL ||
        num_classes == 0) {
        return RANC_ERR_ARG;
    }

    for (c = 0; c < num_classes; c++) {
        if (!isfinite(scores[c]) || scores[c] < 0.0f) {
            return RANC_ERR_RANGE;
        }
    }

    best_score = scores[0];

    for (c = 1; c < num_classes; c++) {
        /*
         * Chi cap nhat khi lon hon.
         * Neu bang nhau thi giu class index nho hon.
         */
        if (scores[c] > best_score) {
            best_score = scores[c];
            best_class = c;
        }
    }

    *prediction = best_class;
    return RANC_OK;
}