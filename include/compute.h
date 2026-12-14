
#ifndef COMPUTE_H
#define COMPUTE_H

#include <stddef.h>
#include <stdint.h>

#include "tensor.h"

/* =========================================
 * 1. Operation Counter
 * ========================================= */

/*
 * MUL: Moi phep nhan thuc te +1.
 * ADD: Moi phep cong thuc te +1.
 * CMP: Moi phep so sanh thuc te +1.
 *
 * MAC = MUL + ADD.
 * Khong dem trung phep toan.
 */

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
 * 3. Compute Engine
 * ========================================= */

typedef struct {
    ComputeStats stats;

} ComputeEngine;


/* =========================================
 * 4. Compute Status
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
 * 5. Compute Engine Initialization
 * ========================================= */

// Khoi tao Compute Engine
void compute_init(ComputeEngine *engine);

// Reset tat ca counters
void compute_reset_stats(ComputeEngine *engine);


/* =========================================
 * 6. Statistics API
 * ========================================= */

// Lay thong ke hien tai
ComputeStatus compute_get_stats(
    const ComputeEngine *engine,
    ComputeStats *stats
);

// Tinh tong MUL + ADD
uint64_t compute_total_arithmetic_ops(
    const ComputeEngine *engine
);


/* =========================================
 * 7. Operation Counter API
 * ========================================= */

// Dem phep nhan
void compute_count_mul(
    ComputeEngine *engine,
    uint64_t count
);

// Dem phep cong
void compute_count_add(
    ComputeEngine *engine,
    uint64_t count
);

// Dem phep so sanh
void compute_count_cmp(
    ComputeEngine *engine,
    uint64_t count
);


/* =========================================
 * 8. Compute API
 * ========================================= */

/*
 * Dot product:
 *
 * output = sum(input[i] * weight[i])
 *
 * Dieu kien:
 * - Input va weight phai hop le.
 * - Input va weight phai cung so phan tu.
 * - Input va weight phai cung dtype.
 * - Chi ho tro INT8 va FLOAT32.
 *
 * Output:
 * - Tensor FLOAT32.
 * - ndim = 1.
 * - shape[0] = 1.
 *
 * Operation count voi N phan tu:
 * - MUL = N.
 * - ADD = N - 1 (N > 0).
 */

ComputeStatus compute_dot_product(
    ComputeEngine *engine,
    const Tensor *input,
    const Tensor *weight,
    Tensor **output
);

#endif /* COMPUTE_H */
