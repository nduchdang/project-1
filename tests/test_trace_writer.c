
#include "trace_writer.h"
#include "test_util.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CORE_INPUTS_TEST_PATH "build/test_core_inputs.csv"
#define NEURON_SPIKES_TEST_PATH "build/test_neuron_spikes.csv"

/* ---------------------------------------------------------
 * Helper: compare complete file content with expected text.
 * --------------------------------------------------------- */

static void check_file_content(
    const char *path,
    const char *expected
)
{
    FILE *fp;
    char buffer[1024];
    size_t bytes_read;

    fp = fopen(path, "r");

    CHECK(fp != NULL);

    if (fp == NULL) {
        return;
    }

    bytes_read = fread(
        buffer,
        1,
        sizeof(buffer) - 1,
        fp
    );

    buffer[bytes_read] = '\0';

    CHECK_EQ(fclose(fp), 0);
    CHECK(strcmp(buffer, expected) == 0);
}

/* ---------------------------------------------------------
 * TEST 1: Invalid arguments.
 * --------------------------------------------------------- */

static void test_trace_writer_invalid_arguments(void)
{
    trace_writer writer = {0};
    ranc_core_trace trace = {0};

    CHECK_EQ(
        trace_writer_open(
            NULL,
            CORE_INPUTS_TEST_PATH,
            NEURON_SPIKES_TEST_PATH
        ),
        -1
    );

    CHECK_EQ(
        trace_writer_open(
            &writer,
            NULL,
            NEURON_SPIKES_TEST_PATH
        ),
        -1
    );

    CHECK_EQ(
        trace_writer_bind(NULL, &trace),
        -1
    );

    CHECK_EQ(
        trace_writer_bind(&writer, NULL),
        -1
    );

    CHECK_EQ(
        trace_writer_status(NULL),
        -1
    );

    CHECK_EQ(
        trace_writer_close(NULL),
        -1
    );
}

/* ---------------------------------------------------------
 * TEST 2: Open and write CSV headers.
 * --------------------------------------------------------- */

static void test_trace_writer_open_and_headers(void)
{
    trace_writer writer = {0};

    const char *expected_core_inputs =
        "tick,core_id,num_axons,axon_spikes_hex\n";

    const char *expected_neuron_spikes =
        "tick,core_id,neuron_id\n";

    remove(CORE_INPUTS_TEST_PATH);
    remove(NEURON_SPIKES_TEST_PATH);

    CHECK_EQ(
        trace_writer_open(
            &writer,
            CORE_INPUTS_TEST_PATH,
            NEURON_SPIKES_TEST_PATH
        ),
        0
    );

    CHECK(writer.core_inputs_fp != NULL);
    CHECK(writer.neuron_spikes_fp != NULL);

    CHECK_EQ(trace_writer_status(&writer), 0);

    CHECK_EQ(trace_writer_close(&writer), 0);

    CHECK(writer.core_inputs_fp == NULL);
    CHECK(writer.neuron_spikes_fp == NULL);

    check_file_content(
        CORE_INPUTS_TEST_PATH,
        expected_core_inputs
    );

    check_file_content(
        NEURON_SPIKES_TEST_PATH,
        expected_neuron_spikes
    );

    remove(CORE_INPUTS_TEST_PATH);
    remove(NEURON_SPIKES_TEST_PATH);
}

/* ---------------------------------------------------------
 * TEST 3: Bind callbacks and write core input trace.
 * --------------------------------------------------------- */

static void test_trace_writer_core_input(void)
{
    trace_writer writer = {0};
    ranc_core_trace trace = {0};

    /*
     * 70 axons require 2 uint64_t words.
     */
    const uint64_t axon_spikes[2] = {
        UINT64_C(0x0123456789abcdef),
        UINT64_C(0xfedcba9876543210)
    };

    const char *expected =
        "tick,core_id,num_axons,axon_spikes_hex\n"
        "5,2,70,0123456789abcdef;fedcba9876543210\n";

    remove(CORE_INPUTS_TEST_PATH);
    remove(NEURON_SPIKES_TEST_PATH);

    CHECK_EQ(
        trace_writer_open(
            &writer,
            CORE_INPUTS_TEST_PATH,
            NEURON_SPIKES_TEST_PATH
        ),
        0
    );

    CHECK_EQ(
        trace_writer_bind(&writer, &trace),
        0
    );

    CHECK(trace.user == &writer);
    CHECK(trace.on_core_input != NULL);
    CHECK(trace.on_neuron_spike != NULL);

    if (trace.on_core_input != NULL) {
        trace.on_core_input(
            trace.user,
            5,
            2,
            axon_spikes,
            70
        );
    }

    CHECK_EQ(trace_writer_status(&writer), 0);

    CHECK_EQ(trace_writer_close(&writer), 0);

    check_file_content(
        CORE_INPUTS_TEST_PATH,
        expected
    );

    remove(CORE_INPUTS_TEST_PATH);
    remove(NEURON_SPIKES_TEST_PATH);
}

/* ---------------------------------------------------------
 * TEST 4: Write neuron spike trace.
 * --------------------------------------------------------- */

static void test_trace_writer_neuron_spike(void)
{
    trace_writer writer = {0};
    ranc_core_trace trace = {0};

    const char *expected =
        "tick,core_id,neuron_id\n"
        "7,3,12\n"
        "8,3,25\n";

    remove(CORE_INPUTS_TEST_PATH);
    remove(NEURON_SPIKES_TEST_PATH);

    CHECK_EQ(
        trace_writer_open(
            &writer,
            CORE_INPUTS_TEST_PATH,
            NEURON_SPIKES_TEST_PATH
        ),
        0
    );

    CHECK_EQ(
        trace_writer_bind(&writer, &trace),
        0
    );

    if (trace.on_neuron_spike != NULL) {
        trace.on_neuron_spike(
            trace.user,
            7,
            3,
            12,
            NULL
        );

        trace.on_neuron_spike(
            trace.user,
            8,
            3,
            25,
            NULL
        );
    }

    CHECK_EQ(trace_writer_status(&writer), 0);

    CHECK_EQ(trace_writer_close(&writer), 0);

    check_file_content(
        NEURON_SPIKES_TEST_PATH,
        expected
    );

    remove(CORE_INPUTS_TEST_PATH);
    remove(NEURON_SPIKES_TEST_PATH);
}

/* ---------------------------------------------------------
 * TEST 5: Zero axons.
 * --------------------------------------------------------- */

static void test_trace_writer_zero_axons(void)
{
    trace_writer writer = {0};
    ranc_core_trace trace = {0};

    const char *expected =
        "tick,core_id,num_axons,axon_spikes_hex\n"
        "0,1,0,\n";

    remove(CORE_INPUTS_TEST_PATH);
    remove(NEURON_SPIKES_TEST_PATH);

    CHECK_EQ(
        trace_writer_open(
            &writer,
            CORE_INPUTS_TEST_PATH,
            NEURON_SPIKES_TEST_PATH
        ),
        0
    );

    CHECK_EQ(
        trace_writer_bind(&writer, &trace),
        0
    );

    if (trace.on_core_input != NULL) {
        trace.on_core_input(
            trace.user,
            0,
            1,
            NULL,
            0
        );
    }

    CHECK_EQ(trace_writer_status(&writer), 0);
    CHECK_EQ(trace_writer_close(&writer), 0);

    check_file_content(
        CORE_INPUTS_TEST_PATH,
        expected
    );

    remove(CORE_INPUTS_TEST_PATH);
    remove(NEURON_SPIKES_TEST_PATH);
}

/* ---------------------------------------------------------
 * MAIN
 * --------------------------------------------------------- */

int main(void)
{
    printf("\n========== TRACE WRITER TESTS ==========\n");

    RUN(test_trace_writer_invalid_arguments);
    RUN(test_trace_writer_open_and_headers);
    RUN(test_trace_writer_core_input);
    RUN(test_trace_writer_neuron_spike);
    RUN(test_trace_writer_zero_axons);

    printf("\nTotal checks : %d\n", test_checks);
    printf("Total errors : %d\n", test_failures);

    return TEST_RESULT();
}
