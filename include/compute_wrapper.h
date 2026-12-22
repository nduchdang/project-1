
#ifndef COMPUTE_WRAPPER_H
#define COMPUTE_WRAPPER_H

#include "compute.h"
#include "tea_layer.h"

/*
 * API cu: layer_id mac dinh = 0.
 */
ComputeStatus compute_run_tea_layer(
    ComputeEngine *engine,
    const TeaLayer *layer,
    const Tensor *input,
    const Tensor *connections,
    Tensor **output
);

/*
 * API moi: ghi nhan compute call theo layer_id.
 */
ComputeStatus compute_run_tea_layer_ex(
    ComputeEngine *engine,
    uint32_t layer_id,
    const TeaLayer *layer,
    const Tensor *input,
    const Tensor *connections,
    Tensor **output
);

#endif
