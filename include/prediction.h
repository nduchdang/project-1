#ifndef RANC_PREDICTION_H
#define RANC_PREDICTION_H

#include <stdint.h>

#include "output_collector.h"
#include "additive_pooling.h"
#include "model_json.h"

/*
 * Prediction Pipeline
 * -------------------
 * OutputCollector -> Tensor -> AdditivePooling -> Prediction
 *
 * scores:
 *   Mang FLOAT32 co meta->num_classes phan tu.
 *
 * prediction:
 *   Class duoc du doan, index tu 0 den num_classes - 1.
 */

/*
 * Chuyen spike counts thanh class scores
 * va chon class co score lon nhat.
 *
 * Return:
 *   RANC_OK          : thanh cong
 *   RANC_ERR_ARG     : tham so khong hop le
 *   RANC_ERR_RANGE   : gia tri nam ngoai pham vi
 *   RANC_ERR_CAPACITY: khong du bo nho
 */
int prediction_from_output_collector(
    const output_collector *collector,
    const ranc_model_meta *meta,
    float *scores,
    uint32_t *prediction
);

#endif