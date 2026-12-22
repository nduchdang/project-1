
#ifndef COMPUTE_H
#define COMPUTE_H

#include <stddef.h>
#include <stdint.h>

#include "tensor.h"

/* =========================================
 * 1. Operation Counter
 * ========================================= */

typedef struct {
    uint64_t mul_count;
    uint64_t add_count;
    uint64_t cmp_count;
} OperationCounter;

/* =========================================
 * 2. Compute Statistics
 * ========================================= */

typedef struct {
    uint64_t compute_calls;
    OperationCounter operations;
} ComputeStats;

/* =========================================
 * 3. Per-call and per-layer records
 * ========================================= */

typedef struct {
    uint64_t call_id;
    uint32_t layer_id;
    OperationCounter operations;
} ComputeCallRecord;

typedef struct {
    uint32_t layer_id;
    uint64_t compute_calls;
    OperationCounter operations;
} ComputeLayerStats;

/* =========================================
 * 4. Compute Engine
 * ========================================= */

typedef struct {
    ComputeStats stats;

    ComputeCallRecord *records;
    size_t record_count;
    size_t record_capacity;

    uint64_t next_call_id;
} ComputeEngine;

/* =========================================
 * 5. Compute Status
 * ========================================= */

typedef enum {
    COMPUTE_OK = 0,
    COMPUTE_ERR_NULL,
    COMPUTE_ERR_INVALID_INPUT,
    COMPUTE_ERR_INVALID_WEIGHT,
    COMPUTE_ERR_INVALID_CONNECTION,
    COMPUTE_ERR_SHAPE_MISMATCH,
    COMPUTE_ERR_DTYPE,
    COMPUTE_ERR_ALLOCATION,
    COMPUTE_ERR_NOT_IMPLEMENTED
} ComputeStatus;

/* =========================================
 * 6. Initialization and lifecycle
 * ========================================= */

void compute_init(ComputeEngine *engine);

void compute_reset_stats(ComputeEngine *engine);

/* Giai phong bo nho lich su compute call. */
void compute_free(ComputeEngine *engine);

/* =========================================
 * 7. Global statistics API
 * ========================================= */

ComputeStatus compute_get_stats(
    const ComputeEngine *engine,
    ComputeStats *stats
);

uint64_t compute_total_arithmetic_ops(
    const ComputeEngine *engine
);

/* =========================================
 * 8. Per-call and per-layer API
 * ========================================= */

/*
 * Ghi nhan mot compute call thanh cong.
 * Ham cap nhat global stats va tao dung mot record.
 */
ComputeStatus compute_record_operations(
    ComputeEngine *engine,
    uint32_t layer_id,
    uint64_t mul_count,
    uint64_t add_count,
    uint64_t cmp_count
);

/* Tim record theo call_id. */
ComputeStatus compute_get_call_record(
    const ComputeEngine *engine,
    uint64_t call_id,
    ComputeCallRecord *record
);

/* Tong hop tat ca call thuoc mot layer. */
ComputeStatus compute_get_layer_stats(
    const ComputeEngine *engine,
    uint32_t layer_id,
    ComputeLayerStats *stats
);

/* =========================================
 * 9. Operation Counter API
 * ========================================= */

void compute_count_mul(
    ComputeEngine *engine,
    uint64_t count
);

void compute_count_add(
    ComputeEngine *engine,
    uint64_t count
);

void compute_count_cmp(
    ComputeEngine *engine,
    uint64_t count
);

/* =========================================
 * 10. Dot Product API
 * ========================================= */

/* API tuong thich nguoc: layer_id mac dinh = 0. */
ComputeStatus compute_dot_product(
    ComputeEngine *engine,
    const Tensor *input,
    const Tensor *weight,
    Tensor **output
);

/* API moi: co layer_id. */
ComputeStatus compute_dot_product_ex(
    ComputeEngine *engine,
    uint32_t layer_id,
    const Tensor *input,
    const Tensor *weight,
    Tensor **output
);

#endif
