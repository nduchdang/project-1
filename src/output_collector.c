
#include "output_collector.h"
#include "ranc_status.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* FLOAT32 bieu dien chinh xac cac so nguyen den 2^24. */
#define OUTPUT_FLOAT32_MAX_EXACT 16777216u


/* Kiem tra collector da khoi tao hop le. */
static int output_collector_is_valid(
    const output_collector *collector)
{
    return collector != NULL &&
           collector->spike_counts != NULL &&
           collector->seen != NULL &&
           collector->num_outputs > 0;
}


/* =========================================================
 * 1. Initialization
 * ========================================================= */

int output_collector_init(output_collector *collector,
                          size_t num_outputs)
{
    uint32_t *counts;
    uint8_t *seen;

    if (collector == NULL || num_outputs == 0) {
        return RANC_ERR_ARG;
    }

    /* Tensor shape su dung int. */
    if (num_outputs > INT_MAX) {
        return RANC_ERR_RANGE;
    }

    /*
     * Caller phai truyen collector chua duoc khoi tao
     * hoac da duoc output_collector_free().
     */
    memset(collector, 0, sizeof(*collector));

    counts = (uint32_t *)calloc(
        num_outputs, sizeof(uint32_t));

    if (counts == NULL) {
        return RANC_ERR_CAPACITY;
    }

    seen = (uint8_t *)calloc(
        num_outputs, sizeof(uint8_t));

    if (seen == NULL) {
        free(counts);
        return RANC_ERR_CAPACITY;
    }

    collector->spike_counts = counts;
    collector->seen = seen;
    collector->num_outputs = num_outputs;

    return RANC_OK;
}


/* =========================================================
 * 2. Reset
 * ========================================================= */

int output_collector_reset(output_collector *collector,
                           uint32_t sample_id)
{
    if (!output_collector_is_valid(collector)) {
        return RANC_ERR_ARG;
    }

    memset(
        collector->spike_counts,
        0,
        collector->num_outputs * sizeof(uint32_t)
    );

    memset(
        collector->seen,
        0,
        collector->num_outputs * sizeof(uint8_t)
    );

    collector->sample_id = sample_id;
    collector->total_spikes = 0;
    collector->last_tick = 0;
    collector->has_last_tick = 0;

    return RANC_OK;
}


/* =========================================================
 * 3. Collect spikes from one tick
 * ========================================================= */

int output_collector_collect_tick(
    output_collector *collector,
    const output_bus *bus,
    uint64_t tick)
{
    size_t i;
    uint64_t unique_count = 0;

    if (!output_collector_is_valid(collector) ||
        bus == NULL) {
        return RANC_ERR_ARG;
    }

    if (bus->len > bus->cap ||
        (bus->len > 0 && bus->ids == NULL)) {
        return RANC_ERR_ARG;
    }

    /* Khong cho phep thu thap lai tick cu. */
    if (collector->has_last_tick &&
        tick <= collector->last_tick) {
        return RANC_ERR_RANGE;
    }

    /*
     * Buoc 1: kiem tra toan bo ID truoc khi cap nhat
     * bo dem. Neu sai thi khong cap nhat du lieu.
     */
    for (i = 0; i < bus->len; i++) {
        if (bus->ids[i] >= collector->num_outputs) {
            return RANC_ERR_RANGE;
        }
    }

    /* Bat dau theo doi duplicate cua tick hien tai. */
    memset(
        collector->seen,
        0,
        collector->num_outputs * sizeof(uint8_t)
    );

    /*
     * Buoc 2: xac dinh cac output ID duy nhat.
     * Moi neuron chi dem mot lan trong mot tick.
     */
    for (i = 0; i < bus->len; i++) {
        uint32_t id = bus->ids[i];

        if (collector->seen[id] == 0) {
            collector->seen[id] = 1;

            if (collector->spike_counts[id] == UINT32_MAX) {
                memset(
                    collector->seen,
                    0,
                    collector->num_outputs
                );
                return RANC_ERR_CAPACITY;
            }

            unique_count++;
        }
    }

    /* Kiem tra tran tong so spike. */
    if (unique_count > UINT64_MAX - collector->total_spikes) {
        memset(
            collector->seen,
            0,
            collector->num_outputs
        );
        return RANC_ERR_CAPACITY;
    }

    /*
     * Buoc 3: cong moi output ID duy nhat.
     * Gia tri 2 danh dau ID da duoc cong.
     */
    for (i = 0; i < bus->len; i++) {
        uint32_t id = bus->ids[i];

        if (collector->seen[id] == 1) {
            collector->spike_counts[id]++;
            collector->seen[id] = 2;
        }
    }

    /* Ket thuc tick. */
    memset(
        collector->seen,
        0,
        collector->num_outputs
    );

    collector->total_spikes += unique_count;
    collector->last_tick = tick;
    collector->has_last_tick = 1;

    return RANC_OK;
}


/* =========================================================
 * 4. Convert to Tensor
 * ========================================================= */

int output_collector_to_tensor(
    const output_collector *collector,
    Tensor **output)
{
    Tensor *tensor;
    float *data;
    int shape[1];
    size_t i;

    if (output == NULL) {
        return RANC_ERR_ARG;
    }

    *output = NULL;

    if (!output_collector_is_valid(collector)) {
        return RANC_ERR_ARG;
    }

    shape[0] = (int)collector->num_outputs;

    tensor = tensor_zeros(
        1,
        shape,
        TENSOR_FLOAT32
    );

    if (tensor == NULL) {
        return RANC_ERR_CAPACITY;
    }

    data = (float *)tensor->data;

    for (i = 0; i < collector->num_outputs; i++) {

        /*
         * Khong cho phep mat do chinh xac khi
         * chuyen uint32_t sang float32.
         */
        if (collector->spike_counts[i] >
            OUTPUT_FLOAT32_MAX_EXACT) {

            tensor_free(tensor);
            return RANC_ERR_RANGE;
        }

        data[i] = (float)collector->spike_counts[i];
    }

    *output = tensor;

    return RANC_OK;
}


/* =========================================================
 * 5. Memory management
 * ========================================================= */

void output_collector_free(output_collector *collector)
{
    if (collector == NULL) {
        return;
    }

    free(collector->spike_counts);
    free(collector->seen);

    memset(collector, 0, sizeof(*collector));
}
