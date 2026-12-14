#ifndef COMPUTE_WRAPPER_H
#define COMPUTE_WRAPPER_H

#include "compute.h"
#include "tea_layer.h"

/*
 * Execute a complete TeaLayer forward pass
 * and update Compute Engine statistics.
 */
ComputeStatus compute_run_tea_layer(
    ComputeEngine *engine,
    const TeaLayer *layer,
    const Tensor *input,
    const Tensor *connections,
    Tensor **output
);

#endif