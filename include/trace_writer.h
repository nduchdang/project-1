#ifndef TRACE_WRITER_H
#define TRACE_WRITER_H

#include <stdio.h>

#include "core_controller.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct trace_writer {
    FILE *core_inputs_fp;
    FILE *neuron_spikes_fp;
    int error;
} trace_writer;

/*
 * Mo hai file CSV:
 *   core_inputs_path  : vector axon dau vao cua tung Core.
 *   neuron_spikes_path: neuron phat spike.
 *
 * Tra ve 0 neu thanh cong, -1 neu loi.
 */
int trace_writer_open(
    trace_writer *writer,
    const char *core_inputs_path,
    const char *neuron_spikes_path
);

/* Gan cac callback cua Trace vao ranc_core_trace. */
int trace_writer_bind(
    trace_writer *writer,
    ranc_core_trace *trace
);

/* Dong hai file CSV va tra ve trang thai ghi. */
int trace_writer_close(trace_writer *writer);

/* Kiem tra loi ghi file trong qua trinh simulation. */
int trace_writer_status(const trace_writer *writer);

#ifdef __cplusplus
}
#endif

#endif