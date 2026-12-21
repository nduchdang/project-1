
#include "output_collector.h"
#include "ranc_status.h"
#include "test_util.h"

#include <stdint.h>
#include <limits.h>
#include <string.h>

/* =========================================================
 * Helper functions
 * ========================================================= */

/* Khoi tao OutputBus va OutputCollector cho moi test. */
static int setup_collector(output_collector *collector,
                           output_bus *bus,
                           size_t num_outputs)
{
    if (collector == NULL || bus == NULL) {
        return RANC_ERR_ARG;
    }

    memset(collector, 0, sizeof(*collector));
    output_bus_init(bus);

    return output_collector_init(collector, num_outputs);
}

/* Giai phong tai nguyen sau moi test. */
static void teardown_collector(output_collector *collector,
                               output_bus *bus)
{
    output_collector_free(collector);
    output_bus_free(bus);
}

/*
 * Gui danh sach spike trong mot tick.
 *
 * Sau khi collect thanh cong thi flush OutputBus.
 */
static int send_tick(output_collector *collector,
                     output_bus *bus,
                     uint64_t tick,
                     const uint32_t *ids,
                     size_t count)
{
    size_t i;
    int rc;

    if (collector == NULL || bus == NULL ||
        (count > 0 && ids == NULL)) {
        return RANC_ERR_ARG;
    }

    for (i = 0; i < count; i++) {
        rc = output_bus_push(bus, ids[i]);

        if (rc != RANC_OK) {
            return rc;
        }
    }

    rc = output_collector_collect_tick(collector, bus, tick);

    if (rc != RANC_OK) {
        return rc;
    }

    return output_bus_flush(bus, tick, NULL);
}


/* =========================================================
 * Test 1: Initialization
 * ========================================================= */

static void test_output_collector_init(void)
{
    output_collector collector = {0};

    int rc = output_collector_init(&collector, 250);

    CHECK_EQ(rc, RANC_OK);
    CHECK_EQ(collector.num_outputs, 250);
    CHECK(collector.spike_counts != NULL);
    CHECK(collector.seen != NULL);
    CHECK_EQ(collector.total_spikes, 0);
    CHECK_EQ(collector.has_last_tick, 0);

    if (rc == RANC_OK) {
        for (size_t i = 0; i < 250; i++) {
            CHECK_EQ(collector.spike_counts[i], 0);
        }
    }

    output_collector_free(&collector);
}


/* =========================================================
 * Test 2: Invalid initialization
 * ========================================================= */

static void test_output_collector_invalid_init(void)
{
    output_collector collector = {0};

    CHECK_EQ(
        output_collector_init(NULL, 250),
        RANC_ERR_ARG
    );

    CHECK_EQ(
        output_collector_init(&collector, 0),
        RANC_ERR_ARG
    );

    CHECK_EQ(
        output_collector_init(&collector,
                              (size_t)INT_MAX + 1u),
        RANC_ERR_RANGE
    );

    output_collector_free(&collector);
}


/* =========================================================
 * Test 3: Reset collector
 * ========================================================= */

static void test_output_collector_reset(void)
{
    output_collector collector = {0};
    output_bus bus;

    const uint32_t ids[] = {2, 5, 10};

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    rc = send_tick(&collector, &bus, 5, ids, 3);

    CHECK_EQ(rc, RANC_OK);
    CHECK_EQ(collector.total_spikes, 3);

    rc = output_collector_reset(&collector, 99);

    CHECK_EQ(rc, RANC_OK);
    CHECK_EQ(collector.sample_id, 99);
    CHECK_EQ(collector.total_spikes, 0);
    CHECK_EQ(collector.last_tick, 0);
    CHECK_EQ(collector.has_last_tick, 0);

    CHECK_EQ(collector.spike_counts[2], 0);
    CHECK_EQ(collector.spike_counts[5], 0);
    CHECK_EQ(collector.spike_counts[10], 0);

    /* Sau reset, tick 0 duoc chap nhan. */
    {
        const uint32_t next_ids[] = {2};

        rc = send_tick(
            &collector, &bus, 0, next_ids, 1
        );

        CHECK_EQ(rc, RANC_OK);
        CHECK_EQ(collector.spike_counts[2], 1);
    }

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 4: Single spike
 * ========================================================= */

static void test_output_collector_single_spike(void)
{
    output_collector collector = {0};
    output_bus bus;

    const uint32_t ids[] = {7};

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    rc = send_tick(&collector, &bus, 0, ids, 1);

    CHECK_EQ(rc, RANC_OK);
    CHECK_EQ(collector.spike_counts[7], 1);
    CHECK_EQ(collector.total_spikes, 1);

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 5: Multiple spikes across different ticks
 * ========================================================= */

static void test_output_collector_multiple_ticks(void)
{
    output_collector collector = {0};
    output_bus bus;

    const uint32_t ids[] = {0};

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    rc = send_tick(&collector, &bus, 0, ids, 1);
    CHECK_EQ(rc, RANC_OK);

    rc = send_tick(&collector, &bus, 1, ids, 1);
    CHECK_EQ(rc, RANC_OK);

    rc = send_tick(&collector, &bus, 2, ids, 1);
    CHECK_EQ(rc, RANC_OK);

    CHECK_EQ(collector.spike_counts[0], 3);
    CHECK_EQ(collector.total_spikes, 3);
    CHECK_EQ(collector.last_tick, 2);

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 6: Multiple output neurons
 * ========================================================= */

static void test_output_collector_multiple_neurons(void)
{
    output_collector collector = {0};
    output_bus bus;

    const uint32_t ids[] = {0, 1, 3, 10, 249};

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    rc = send_tick(&collector, &bus, 0, ids, 5);

    CHECK_EQ(rc, RANC_OK);

    CHECK_EQ(collector.spike_counts[0], 1);
    CHECK_EQ(collector.spike_counts[1], 1);
    CHECK_EQ(collector.spike_counts[2], 0);
    CHECK_EQ(collector.spike_counts[3], 1);
    CHECK_EQ(collector.spike_counts[10], 1);
    CHECK_EQ(collector.spike_counts[249], 1);

    CHECK_EQ(collector.total_spikes, 5);

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 7: Duplicate spike in the same tick
 * ========================================================= */

static void test_output_collector_duplicate_spike(void)
{
    output_collector collector = {0};
    output_bus bus;

    const uint32_t ids[] = {5, 5, 5, 1, 1, 9};

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    rc = send_tick(&collector, &bus, 0, ids, 6);

    CHECK_EQ(rc, RANC_OK);

    /* Moi neuron chi dem mot lan trong tick 0. */
    CHECK_EQ(collector.spike_counts[5], 1);
    CHECK_EQ(collector.spike_counts[1], 1);
    CHECK_EQ(collector.spike_counts[9], 1);

    CHECK_EQ(collector.total_spikes, 3);

    /* Tick 1 co the dem lai cac neuron nay. */
    {
        const uint32_t next_ids[] = {5, 1};

        rc = send_tick(
            &collector, &bus, 1, next_ids, 2
        );

        CHECK_EQ(rc, RANC_OK);
        CHECK_EQ(collector.spike_counts[5], 2);
        CHECK_EQ(collector.spike_counts[1], 2);
        CHECK_EQ(collector.total_spikes, 5);
    }

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 8: Invalid output neuron ID
 * ========================================================= */

static void test_output_collector_invalid_neuron_id(void)
{
    output_collector collector = {0};
    output_bus bus;

    const uint32_t invalid_ids[] = {1, 249, 250};

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    for (size_t i = 0; i < 3; i++) {
        rc = output_bus_push(&bus, invalid_ids[i]);
        CHECK_EQ(rc, RANC_OK);

        if (rc != RANC_OK) {
            teardown_collector(&collector, &bus);
            return;
        }
    }

    /* ID 250 khong hop le. */
    rc = output_collector_collect_tick(
        &collector, &bus, 0
    );

    CHECK_EQ(rc, RANC_ERR_RANGE);

    /* Khong duoc cap nhat mot phan. */
    CHECK_EQ(collector.spike_counts[1], 0);
    CHECK_EQ(collector.spike_counts[249], 0);
    CHECK_EQ(collector.total_spikes, 0);
    CHECK_EQ(collector.has_last_tick, 0);

    /* Don bus va thu lai tick 0 voi ID hop le. */
    output_bus_flush(&bus, 0, NULL);

    {
        const uint32_t valid_ids[] = {1};

        rc = send_tick(
            &collector, &bus, 0, valid_ids, 1
        );

        CHECK_EQ(rc, RANC_OK);
        CHECK_EQ(collector.spike_counts[1], 1);
    }

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 9: Tick must increase
 * ========================================================= */

static void test_output_collector_tick_order(void)
{
    output_collector collector = {0};
    output_bus bus;

    const uint32_t ids[] = {2};

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    rc = send_tick(&collector, &bus, 5, ids, 1);
    CHECK_EQ(rc, RANC_OK);

    /* Khong chap nhan lai tick 5. */
    output_bus_push(&bus, 2);

    rc = output_collector_collect_tick(
        &collector, &bus, 5
    );

    CHECK_EQ(rc, RANC_ERR_RANGE);

    output_bus_flush(&bus, 5, NULL);

    /* Khong chap nhan tick nho hon tick truoc. */
    rc = send_tick(&collector, &bus, 4, ids, 1);

    CHECK_EQ(rc, RANC_ERR_RANGE);

    CHECK_EQ(collector.spike_counts[2], 1);
    CHECK_EQ(collector.total_spikes, 1);

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 10: Empty tick
 * ========================================================= */

static void test_output_collector_empty_tick(void)
{
    output_collector collector = {0};
    output_bus bus;

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    rc = send_tick(
        &collector, &bus, 0, NULL, 0
    );

    CHECK_EQ(rc, RANC_OK);
    CHECK_EQ(collector.total_spikes, 0);
    CHECK_EQ(collector.last_tick, 0);
    CHECK_EQ(collector.has_last_tick, 1);

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 11: Output Tensor shape and dtype
 * ========================================================= */

static void test_output_collector_tensor_shape(void)
{
    output_collector collector = {0};
    output_bus bus;

    Tensor *output = NULL;

    const uint32_t ids[] = {0, 1, 2};

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    rc = send_tick(&collector, &bus, 0, ids, 3);
    CHECK_EQ(rc, RANC_OK);

    rc = output_collector_to_tensor(
        &collector, &output
    );

    CHECK_EQ(rc, RANC_OK);
    CHECK(output != NULL);

    if (output != NULL) {
        CHECK(tensor_is_valid(output));
        CHECK_EQ(output->ndim, 1);
        CHECK_EQ(output->shape[0], 250);
        CHECK_EQ(output->num_elements, 250);
        CHECK_EQ(output->dtype, TENSOR_FLOAT32);

        tensor_free(output);
    }

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 12: Output Tensor data order
 * ========================================================= */

static void test_output_collector_tensor_order(void)
{
    output_collector collector = {0};
    output_bus bus;

    Tensor *output = NULL;

    const uint32_t tick0[] = {0, 1, 3};
    const uint32_t tick1[] = {0, 3};
    const uint32_t tick2[] = {0};

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    rc = send_tick(&collector, &bus, 0, tick0, 3);
    CHECK_EQ(rc, RANC_OK);

    rc = send_tick(&collector, &bus, 1, tick1, 2);
    CHECK_EQ(rc, RANC_OK);

    rc = send_tick(&collector, &bus, 2, tick2, 1);
    CHECK_EQ(rc, RANC_OK);

    rc = output_collector_to_tensor(
        &collector, &output
    );

    CHECK_EQ(rc, RANC_OK);

    if (output != NULL) {
        float *data = (float *)output->data;

        CHECK(data[0] == 3.0f);
        CHECK(data[1] == 1.0f);
        CHECK(data[2] == 0.0f);
        CHECK(data[3] == 2.0f);
        CHECK(data[4] == 0.0f);
        CHECK(data[249] == 0.0f);

        tensor_free(output);
    }

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 13: Counter overflow
 * ========================================================= */

static void test_output_collector_counter_overflow(void)
{
    output_collector collector = {0};
    output_bus bus;

    const uint32_t ids[] = {0};

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    collector.spike_counts[0] = UINT32_MAX;

    rc = output_bus_push(&bus, ids[0]);
    CHECK_EQ(rc, RANC_OK);

    rc = output_collector_collect_tick(
        &collector, &bus, 0
    );

    CHECK_EQ(rc, RANC_ERR_CAPACITY);
    CHECK_EQ(collector.spike_counts[0], UINT32_MAX);
    CHECK_EQ(collector.total_spikes, 0);
    CHECK_EQ(collector.has_last_tick, 0);

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 14: Tensor float32 precision limit
 * ========================================================= */

static void test_output_collector_tensor_precision(void)
{
    output_collector collector = {0};
    output_bus bus;

    Tensor *output = NULL;

    int rc = setup_collector(&collector, &bus, 250);

    CHECK_EQ(rc, RANC_OK);

    if (rc != RANC_OK) {
        teardown_collector(&collector, &bus);
        return;
    }

    /*
     * 2^24 + 1 khong the bieu dien chinh xac
     * bang FLOAT32.
     */
    collector.spike_counts[0] = 16777217u;

    rc = output_collector_to_tensor(
        &collector, &output
    );

    CHECK_EQ(rc, RANC_ERR_RANGE);
    CHECK(output == NULL);

    teardown_collector(&collector, &bus);
}


/* =========================================================
 * Test 15: Invalid arguments
 * ========================================================= */

static void test_output_collector_invalid_arguments(void)
{
    output_collector collector = {0};
    output_bus bus;

    output_bus_init(&bus);

    CHECK_EQ(
        output_collector_reset(NULL, 0),
        RANC_ERR_ARG
    );

    CHECK_EQ(
        output_collector_collect_tick(NULL, &bus, 0),
        RANC_ERR_ARG
    );

    CHECK_EQ(
        output_collector_collect_tick(&collector, NULL, 0),
        RANC_ERR_ARG
    );

    CHECK_EQ(
        output_collector_to_tensor(NULL, NULL),
        RANC_ERR_ARG
    );

    CHECK_EQ(
        output_collector_collect_tick(
            &collector, &bus, 0
        ),
        RANC_ERR_ARG
    );

    {
        Tensor *output = NULL;

        CHECK_EQ(
            output_collector_to_tensor(
                &collector, &output
            ),
            RANC_ERR_ARG
        );

        CHECK(output == NULL);
    }

    /* Bus bi loi cau truc: len > cap. */
    {
        output_collector valid_collector = {0};
        output_bus invalid_bus = {0};

        int rc = output_collector_init(
            &valid_collector, 250
        );

        CHECK_EQ(rc, RANC_OK);

        if (rc == RANC_OK) {
            invalid_bus.len = 1;

            CHECK_EQ(
                output_collector_collect_tick(
                    &valid_collector,
                    &invalid_bus,
                    0
                ),
                RANC_ERR_ARG
            );
        }

        output_collector_free(&valid_collector);
    }

    output_bus_free(&bus);
}


/* =========================================================
 * Main
 * ========================================================= */

int main(void)
{
    printf("\n=== OUTPUT COLLECTOR TESTS ===\n");

    RUN(test_output_collector_init);
    RUN(test_output_collector_invalid_init);
    RUN(test_output_collector_reset);
    RUN(test_output_collector_single_spike);
    RUN(test_output_collector_multiple_ticks);
    RUN(test_output_collector_multiple_neurons);
    RUN(test_output_collector_duplicate_spike);
    RUN(test_output_collector_invalid_neuron_id);
    RUN(test_output_collector_tick_order);
    RUN(test_output_collector_empty_tick);
    RUN(test_output_collector_tensor_shape);
    RUN(test_output_collector_tensor_order);
    RUN(test_output_collector_counter_overflow);
    RUN(test_output_collector_tensor_precision);
    RUN(test_output_collector_invalid_arguments);

    printf("\n");

    return TEST_RESULT();
}
