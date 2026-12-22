#ifndef RANC_CORE_CONTROLLER_H
#define RANC_CORE_CONTROLLER_H

#include <stdint.h>

#include "grid.h"
#include "output_bus.h"
#include "ranc_config.h"
#include "csram_row.h"

/*
 * Callback ghi nhận vector axon đầu vào của một Core.
 *
 * axon_spikes:
 *     Bit vector biểu diễn trạng thái spike của các axon.
 *
 * num_axons:
 *     Số axon của Core.
 */
typedef void (*ranc_core_input_trace_fn)(
    void *user,
    uint64_t tick,
    uint32_t core_id,
    const uint64_t *axon_spikes,
    uint32_t num_axons
);

/*
 * Callback ghi nhận neuron phát spike.
 *
 * row chứa thông tin cấu hình neuron:
 * connection, weights, leak, threshold,
 * destination offset và destination axon.
 */
typedef void (*ranc_neuron_spike_trace_fn)(
    void *user,
    uint64_t tick,
    uint32_t core_id,
    uint32_t neuron_id,
    const csram_row_t *row
);

/* Các callback trace tùy chọn. */
typedef struct ranc_core_trace {
    void *user;

    ranc_core_input_trace_fn on_core_input;

    ranc_neuron_spike_trace_fn on_neuron_spike;

} ranc_core_trace;


/*
 * Hàm Core Controller hiện tại.
 * Giữ lại API cũ để không ảnh hưởng những nơi đang sử dụng.
 */
int core_controller_tick(
    ranc_grid *g,
    ranc_core *c,
    const ranc_config *cfg,
    uint64_t tick,
    output_bus *out
);


/*
 * Phiên bản có hỗ trợ trace.
 * trace có thể là NULL nếu không cần ghi dữ liệu.
 */
int core_controller_tick_traced(
    ranc_grid *g,
    ranc_core *c,
    const ranc_config *cfg,
    uint64_t tick,
    output_bus *out,
    const ranc_core_trace *trace
);

#endif