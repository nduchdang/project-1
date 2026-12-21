/* Test du doan lop (T27): predict_hook gom spike output bus cua dung tick
 * cho tung anh, cong diem theo pooling (goi code cua A), so voi nhan. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "model_json.h"
#include "output_bus.h"
#include "predict.h"
#include "ranc_status.h"
#include "test_util.h"

#define CSV "build/test_predict.csv"

static void meta_4_2(ranc_model_meta *m)
{
    memset(m, 0, sizeof(*m));
    m->num_classes = 2;
    m->pooling_step = 2; /* lop c = cong c, c+2 */
}

/* 4 cong, 2 lop, latency 2, 2 anh (nhan 1, 0).
 * tick 2 (anh 0): cong 1, 3 -> lop 1 = 2 diem -> du doan 1 (dung).
 * tick 3 (anh 1): cong 1     -> lop 1 = 1     -> du doan 1 (sai, nhan 0). */
static void test_two_images(void)
{
    ranc_model_meta meta;
    predictor p;
    output_bus bus;
    uint8_t labels[2] = {1, 0};
    FILE *fp = fopen(CSV, "wb");
    char line[256];
    int n = 0;

    meta_4_2(&meta);
    CHECK(fp != NULL);
    CHECK_EQ(predictor_init(&p, &meta, 4, 10, 2, 2, labels, fp), RANC_OK);
    output_bus_init(&bus);

    /* tick 1: chua co anh nao ra -> bo qua */
    CHECK_EQ(output_bus_push(&bus, 0), RANC_OK);
    CHECK_EQ(predict_hook(&p, &bus, 1), RANC_OK);
    CHECK_EQ(p.done, 0);
    output_bus_flush(&bus, 0, NULL);

    CHECK_EQ(output_bus_push(&bus, 1), RANC_OK);
    CHECK_EQ(output_bus_push(&bus, 3), RANC_OK);
    CHECK_EQ(predict_hook(&p, &bus, 2), RANC_OK);
    output_bus_flush(&bus, 0, NULL);

    CHECK_EQ(output_bus_push(&bus, 1), RANC_OK);
    CHECK_EQ(predict_hook(&p, &bus, 3), RANC_OK);
    output_bus_flush(&bus, 0, NULL);

    /* tick 4: ngoai so anh -> bo qua */
    CHECK_EQ(predict_hook(&p, &bus, 4), RANC_OK);

    CHECK_EQ(p.done, 2);
    CHECK_EQ(p.correct, 1);
    CHECK(predictor_accuracy(&p) > 0.49 && predictor_accuracy(&p) < 0.51);
    CHECK_EQ(p.confusion[1][1], 1);
    CHECK_EQ(p.confusion[0][1], 1);
    fclose(fp);

    fp = fopen(CSV, "rb");
    while (fp != NULL && fgets(line, sizeof(line), fp) != NULL) {
        if (n == 0) CHECK(strcmp(line, "image,label,prediction,correct,score_0,score_1\n") == 0);
        if (n == 1) CHECK(strcmp(line, "10,1,1,1,0,2\n") == 0);
        if (n == 2) CHECK(strcmp(line, "11,0,1,0,0,1\n") == 0);
        n++;
    }
    if (fp != NULL) fclose(fp);
    CHECK_EQ(n, 3);

    output_bus_free(&bus);
    predictor_free(&p);
    remove(CSV);
}

static void test_errors(void)
{
    ranc_model_meta meta;
    predictor p;
    meta_4_2(&meta);
    CHECK_EQ(predictor_init(NULL, &meta, 4, 0, 1, 2, NULL, NULL), RANC_ERR_ARG);
    CHECK_EQ(predictor_init(&p, &meta, 0, 0, 1, 2, NULL, NULL), RANC_ERR_ARG);
    meta.num_classes = 0;
    CHECK_EQ(predictor_init(&p, &meta, 4, 0, 1, 2, NULL, NULL), RANC_ERR_RANGE);
    CHECK_EQ(predict_hook(NULL, NULL, 2), RANC_ERR_ARG);
    /* khong co nhan: do chinh xac = 0 */
    meta_4_2(&meta);
    CHECK_EQ(predictor_init(&p, &meta, 4, 0, 1, 2, NULL, NULL), RANC_OK);
    CHECK(predictor_accuracy(&p) == 0.0);
    predictor_free(&p);
}

int main(void)
{
    printf("test_predict\n");
    RUN(test_two_images);
    RUN(test_errors);
    return TEST_RESULT();
}
