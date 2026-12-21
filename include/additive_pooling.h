#ifndef RANC_ADDITIVE_POOLING_H
#define RANC_ADDITIVE_POOLING_H

#include <stdint.h>

#include "tensor.h"
#include "model_json.h"

/*
 * AdditivePooling
 * ----------------
 * Gop spike count cua output neurons thanh score cho tung class.
 *
 * score[c] = output[c] + output[c + pooling_step] + ...
 *
 * Vi du num_classes = 10, pooling_step = 10:
 * class 0: output[0], output[10], output[20], ...
 * class 1: output[1], output[11], output[21], ...
 */

/* Tinh score cho tung class.
 * input: Tensor FLOAT32 shape [num_outputs].
 * meta: num_classes va pooling_step.
 * scores: mang FLOAT32 co dung meta->num_classes phan tu.
 */
int additive_pooling_compute(
    const Tensor *input,
    const ranc_model_meta *meta,
    float *scores
);

/* Tim class co score lon nhat.
 * Neu bang diem, chon class co index nho nhat.
 * Neu tat ca score bang 0, ket qua la class 0.
 */
int additive_pooling_predict(
    const float *scores,
    uint32_t num_classes,
    uint32_t *prediction
);

#endif