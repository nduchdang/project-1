#include "prediction.h"

#include "output_collector.h"
#include "output_bus.h"
#include "model_json.h"
#include "ranc_status.h"
#include "test_util.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* =========================================================
 * HELPERS
 * ========================================================= */

/* Tao metadata cho MNIST: 10 classes, pooling step = 10. */
static ranc_model_meta make_meta(
    uint32_t num_classes,
    uint32_t pooling_step)
{
    ranc_model_meta meta;

    memset(&meta, 0, sizeof(meta));

    meta.num_classes = num_classes;
    meta.pooling_step = pooling_step;

    return meta;
}

/*
 * Dua cac output ID vao OutputBus,
 * sau do thu thap vao OutputCollector.
 */
static int collect_ids(
    output_collector *collector,
    uint64_t tick,
    const uint32_t *ids,
    size_t num_ids)
{
    output_bus bus;
    size_t i;
    int rc = RANC_OK;

    output_bus_init(&bus);

    for (i = 0; i < num_ids; i++) {
        rc = output_bus_push(&bus, ids[i]);

        if (rc != RANC_OK) {
            break;
        }
    }

    if (rc == RANC_OK) {
        rc = output_collector_collect_tick(
            collector,
            &bus,
            tick
        );
    }

    output_bus_free(&bus);

    return rc;
}

/* =========================================================
 * TEST 1: COMPLETE PREDICTION PIPELINE
 * ========================================================= */

static void test_prediction_pipeline(void)
{
    output_collector collector = {0};
    ranc_model_meta meta = make_meta(10, 10);

    float scores[10] = {0};
    uint32_t prediction = UINT32_MAX;

    /*
     * Tick 0:
     * Class 3: output 3, 13, 23
     * Class 4: output 4, 14
     *
     * Output 3 bi lap trong cung tick,
     * nen chi duoc dem mot lan.
     */
    static const uint32_t tick0[] = {
        3, 13, 23,
        4, 14,
        3
    };

    /* Tick 1: Class 3 them 2 spike, class 4 them 1 spike. */
    static const uint32_t tick1[] = {
        3, 13,
        4
    };

    CHECK_EQ(
        output_collector_init(&collector, 30),
        RANC_OK
    );

    CHECK_EQ(
        collect_ids(
            &collector,
            0,
            tick0,
            sizeof(tick0) / sizeof(tick0[0])
        ),
        RANC_OK
    );

    CHECK_EQ(
        collect_ids(
            &collector,
            1,
            tick1,
            sizeof(tick1) / sizeof(tick1[0])
        ),
        RANC_OK
    );

    /* Chay toan bo pipeline. */
    CHECK_EQ(
        prediction_from_output_collector(
            &collector,
            &meta,
            scores,
            &prediction
        ),
        RANC_OK
    );

    /*
     * Class 3:
     * output 3  = 2 spikes
     * output 13 = 2 spikes
     * output 23 = 1 spike
     * Total = 5
     */
    CHECK_EQ((int)scores[3], 5);

    /* Class 4: output 4 = 2, output 14 = 1. */
    CHECK_EQ((int)scores[4], 3);

    /* Cac class khac khong co spike. */
    CHECK_EQ((int)scores[0], 0);
    CHECK_EQ((int)scores[1], 0);
    CHECK_EQ((int)scores[2], 0);

    /* Class 3 co score lon nhat. */
    CHECK_EQ(prediction, 3);

    output_collector_free(&collector);
}

/* =========================================================
 * TEST 2: TIE BREAKING
 * ========================================================= */

static void test_prediction_tie(void)
{
    output_collector collector = {0};
    ranc_model_meta meta = make_meta(10, 10);

    float scores[10] = {0};
    uint32_t prediction = UINT32_MAX;

    static const uint32_t ids[] = {
        2, 12,
        5, 15
    };

    CHECK_EQ(
        output_collector_init(&collector, 20),
        RANC_OK
    );

    CHECK_EQ(
        collect_ids(
            &collector,
            0,
            ids,
            sizeof(ids) / sizeof(ids[0])
        ),
        RANC_OK
    );

    CHECK_EQ(
        prediction_from_output_collector(
            &collector,
            &meta,
            scores,
            &prediction
        ),
        RANC_OK
    );

    /*
     * Class 2 = 2
     * Class 5 = 2
     *
     * Khi bang diem, chon class co index nho hon.
     */
    CHECK_EQ((int)scores[2], 2);
    CHECK_EQ((int)scores[5], 2);
    CHECK_EQ(prediction, 2);

    output_collector_free(&collector);
}

/* =========================================================
 * TEST 3: ALL ZERO
 * ========================================================= */

static void test_prediction_all_zero(void)
{
    output_collector collector = {0};
    ranc_model_meta meta = make_meta(10, 10);

    float scores[10] = {0};
    uint32_t prediction = UINT32_MAX;
    int i;

    CHECK_EQ(
        output_collector_init(&collector, 20),
        RANC_OK
    );

    /* Khong co spike nao duoc thu thap. */
    CHECK_EQ(
        prediction_from_output_collector(
            &collector,
            &meta,
            scores,
            &prediction
        ),
        RANC_OK
    );

    for (i = 0; i < 10; i++) {
        CHECK_EQ((int)scores[i], 0);
    }

    /* Tat ca score = 0 -> prediction = 0. */
    CHECK_EQ(prediction, 0);

    output_collector_free(&collector);
}

/* =========================================================
 * TEST 4: INVALID ARGUMENTS
 * ========================================================= */

static void test_prediction_invalid_arguments(void)
{
    output_collector collector = {0};
    ranc_model_meta meta = make_meta(10, 10);

    float scores[10] = {0};
    uint32_t prediction = 0;

    CHECK_EQ(
        prediction_from_output_collector(
            NULL,
            &meta,
            scores,
            &prediction
        ),
        RANC_ERR_ARG
    );

    CHECK_EQ(
        prediction_from_output_collector(
            &collector,
            NULL,
            scores,
            &prediction
        ),
        RANC_ERR_ARG
    );

    CHECK_EQ(
        prediction_from_output_collector(
            &collector,
            &meta,
            NULL,
            &prediction
        ),
        RANC_ERR_ARG
    );

    CHECK_EQ(
        prediction_from_output_collector(
            &collector,
            &meta,
            scores,
            NULL
        ),
        RANC_ERR_ARG
    );
}

/* =========================================================
 * TEST 5: INVALID COLLECTOR
 * ========================================================= */

static void test_prediction_invalid_collector(void)
{
    output_collector collector = {0};
    ranc_model_meta meta = make_meta(10, 10);

    float scores[10] = {0};
    uint32_t prediction = 0;

    /* Collector chua duoc khoi tao. */
    CHECK_EQ(
        prediction_from_output_collector(
            &collector,
            &meta,
            scores,
            &prediction
        ),
        RANC_ERR_ARG
    );
}

/* =========================================================
 * MAIN
 * ========================================================= */

int main(void)
{
    printf("\n========== PREDICTION TESTS ==========\n");

    RUN(test_prediction_pipeline);
    RUN(test_prediction_tie);
    RUN(test_prediction_all_zero);
    RUN(test_prediction_invalid_arguments);
    RUN(test_prediction_invalid_collector);

    return TEST_RESULT();
}
