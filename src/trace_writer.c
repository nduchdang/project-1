
#include "trace_writer.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* =========================================================
 * Callback: ghi vector axon dau vao cua mot Core.
 *
 * Moi callback tao mot dong:
 * tick,core_id,num_axons,word0;word1;...
 *
 * Moi word la 64 bit, hien thi duoi dang hexadecimal.
 * ========================================================= */
static void trace_on_core_input(
    void *user,
    uint64_t tick,
    uint32_t core_id,
    const uint64_t *axon_spikes,
    uint32_t num_axons
)
{
    trace_writer *writer = (trace_writer *)user;
    uint32_t num_words;
    uint32_t i;

    if (writer == NULL || writer->core_inputs_fp == NULL) {
        return;
    }

    if (axon_spikes == NULL && num_axons > 0) {
        writer->error = 1;
        return;
    }

    num_words = (num_axons + 63u) / 64u;

    if (fprintf(
            writer->core_inputs_fp,
            "%" PRIu64 ",%" PRIu32 ",%" PRIu32 ",",
            tick,
            core_id,
            num_axons
        ) < 0) {
        writer->error = 1;
        return;
    }

    for (i = 0; i < num_words; i++) {
        if (i > 0 &&
            fputc(';', writer->core_inputs_fp) == EOF) {
            writer->error = 1;
            return;
        }

        if (fprintf(
                writer->core_inputs_fp,
                "%016" PRIx64,
                axon_spikes[i]
            ) < 0) {
            writer->error = 1;
            return;
        }
    }

    if (fputc('\n', writer->core_inputs_fp) == EOF) {
        writer->error = 1;
    }
}

/* =========================================================
 * Callback: ghi nhan neuron phat spike.
 *
 * Moi callback tao mot dong:
 * tick,core_id,neuron_id
 * ========================================================= */
static void trace_on_neuron_spike(
    void *user,
    uint64_t tick,
    uint32_t core_id,
    uint32_t neuron_id,
    const csram_row_t *row
)
{
    trace_writer *writer = (trace_writer *)user;

    (void)row;

    if (writer == NULL || writer->neuron_spikes_fp == NULL) {
        return;
    }

    if (fprintf(
            writer->neuron_spikes_fp,
            "%" PRIu64 ",%" PRIu32 ",%" PRIu32 "\n",
            tick,
            core_id,
            neuron_id
        ) < 0) {
        writer->error = 1;
    }
}

/* =========================================================
 * Mo file va ghi header CSV.
 * ========================================================= */
int trace_writer_open(
    trace_writer *writer,
    const char *core_inputs_path,
    const char *neuron_spikes_path
)
{
    if (writer == NULL ||
        core_inputs_path == NULL ||
        neuron_spikes_path == NULL) {
        return -1;
    }

    memset(writer, 0, sizeof(*writer));

    writer->core_inputs_fp = fopen(core_inputs_path, "w");

    if (writer->core_inputs_fp == NULL) {
        writer->error = 1;
        return -1;
    }

    writer->neuron_spikes_fp = fopen(neuron_spikes_path, "w");

    if (writer->neuron_spikes_fp == NULL) {
        writer->error = 1;
        fclose(writer->core_inputs_fp);
        writer->core_inputs_fp = NULL;
        return -1;
    }

    if (fprintf(
            writer->core_inputs_fp,
            "tick,core_id,num_axons,axon_spikes_hex\n"
        ) < 0 ||
        fprintf(
            writer->neuron_spikes_fp,
            "tick,core_id,neuron_id\n"
        ) < 0) {
        writer->error = 1;
        trace_writer_close(writer);
        return -1;
    }

    return 0;
}

/* =========================================================
 * Gan callback vao ranc_core_trace.
 * ========================================================= */
int trace_writer_bind(
    trace_writer *writer,
    ranc_core_trace *trace
)
{
    if (writer == NULL ||
        trace == NULL ||
        writer->core_inputs_fp == NULL ||
        writer->neuron_spikes_fp == NULL ||
        writer->error) {
        return -1;
    }

    trace->user = writer;
    trace->on_core_input = trace_on_core_input;
    trace->on_neuron_spike = trace_on_neuron_spike;

    return 0;
}

/* =========================================================
 * Tra ve trang thai ghi file.
 * ========================================================= */
int trace_writer_status(const trace_writer *writer)
{
    if (writer == NULL || writer->error) {
        return -1;
    }

    if (writer->core_inputs_fp != NULL &&
        ferror(writer->core_inputs_fp)) {
        return -1;
    }

    if (writer->neuron_spikes_fp != NULL &&
        ferror(writer->neuron_spikes_fp)) {
        return -1;
    }

    return 0;
}

/* =========================================================
 * Dong file.
 * ========================================================= */
int trace_writer_close(trace_writer *writer)
{
    int rc = 0;

    if (writer == NULL) {
        return -1;
    }

    if (writer->core_inputs_fp != NULL) {
        if (fflush(writer->core_inputs_fp) != 0) {
            rc = -1;
        }

        if (fclose(writer->core_inputs_fp) != 0) {
            rc = -1;
        }

        writer->core_inputs_fp = NULL;
    }

    if (writer->neuron_spikes_fp != NULL) {
        if (fflush(writer->neuron_spikes_fp) != 0) {
            rc = -1;
        }

        if (fclose(writer->neuron_spikes_fp) != 0) {
            rc = -1;
        }

        writer->neuron_spikes_fp = NULL;
    }

    if (writer->error) {
        rc = -1;
    }

    return rc;
}
