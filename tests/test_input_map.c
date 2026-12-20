#include "input_map.h"
#include "ranc_status.h"
#include "test_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Tim packet (x, y, axon) trong tick; tra 1 neu co. */
static int has_packet(const ranc_model *m, uint32_t tick, uint32_t x,
                      uint32_t y, uint32_t axon)
{
    uint32_t i;
    if (tick >= m->num_ticks) {
        return 0;
    }
    for (i = 0; i < m->ticks[tick].len; i++) {
        const ranc_in_packet *p = &m->ticks[tick].items[i];
        if (p->x == x && p->y == y && p->axon == axon) {
            return 1;
        }
    }
    return 0;
}

/* Anh chi co 1 pixel sang. */
static void one_pixel(uint8_t *img, uint32_t p, uint8_t value)
{
    memset(img, 0, MNIST_PIXELS);
    img[p] = value;
}

static void test_config1_slices(void)
{
    ranc_model_meta meta, from_file;
    model_meta_config1(&meta);
    CHECK_EQ(meta.num_slices, 4);
    CHECK_EQ(meta.slice_start[0], 0);
    CHECK_EQ(meta.slice_end[0], 256);
    CHECK_EQ(meta.slice_start[1], 176);
    CHECK_EQ(meta.slice_end[1], 432);
    CHECK_EQ(meta.slice_start[2], 352);
    CHECK_EQ(meta.slice_end[2], 608);
    CHECK_EQ(meta.slice_start[3], 528);
    CHECK_EQ(meta.slice_end[3], 784);
    CHECK_EQ(meta.num_classes, 10);
    CHECK_EQ(meta.pooling_step, 10);
    /* trung khop fixtures/model_meta.json */
    CHECK_EQ(model_meta_load(&from_file, "fixtures/model_meta.json"), RANC_OK);
    CHECK(memcmp(&meta, &from_file, sizeof(meta)) == 0);
}

/* Anh trang toan bo: moi lat cat sinh du 256 packet, dung core / axon. */
static void test_full_image(void)
{
    ranc_config cfg;
    ranc_model_meta meta;
    ranc_model m;
    uint8_t img[MNIST_PIXELS];
    uint32_t j, i, n = 0;
    ranc_config_default(&cfg);
    model_meta_config1(&meta);
    model_init(&m);
    memset(img, 255, sizeof(img));
    CHECK_EQ(input_map_image(&m, &meta, &cfg, img, MNIST_PIXELS, 0), RANC_OK);
    CHECK_EQ(m.num_ticks, 1);
    CHECK_EQ(m.ticks[0].len, 4 * 256);
    /* thu tu: core 0 axon 0..255, roi core 1, ... */
    for (j = 0; j < 4; j++) {
        for (i = 0; i < 256; i++, n++) {
            const ranc_in_packet *p = &m.ticks[0].items[n];
            if (p->x != j || p->y != 0 || p->axon != i || p->tick != 0) {
                CHECK(0);
                j = 4;
                break;
            }
        }
    }
    model_free(&m);
}

/* Pixel 783 -> core 3, axon 255 (783 - 528). */
static void test_last_pixel(void)
{
    ranc_config cfg;
    ranc_model_meta meta;
    ranc_model m;
    uint8_t img[MNIST_PIXELS];
    ranc_config_default(&cfg);
    model_meta_config1(&meta);
    model_init(&m);
    one_pixel(img, 783, 200);
    CHECK_EQ(input_map_image(&m, &meta, &cfg, img, MNIST_PIXELS, 0), RANC_OK);
    CHECK_EQ(m.ticks[0].len, 1);
    CHECK(has_packet(&m, 0, 3, 0, 255));
    model_free(&m);
}

/* Pixel p trong vung chong 176..255: o core 0 axon p VA core 1 axon p-176. */
static void test_overlap(void)
{
    ranc_config cfg;
    ranc_model_meta meta;
    ranc_model m;
    uint8_t img[MNIST_PIXELS];
    uint32_t p;
    int ok = 1;
    ranc_config_default(&cfg);
    model_meta_config1(&meta);
    for (p = 176; p <= 255; p++) {
        model_init(&m);
        one_pixel(img, p, 128);
        CHECK_EQ(input_map_image(&m, &meta, &cfg, img, MNIST_PIXELS, 0), RANC_OK);
        if (m.ticks[0].len != 2 || !has_packet(&m, 0, 0, 0, p) ||
            !has_packet(&m, 0, 1, 0, p - 176)) {
            ok = 0;
        }
        model_free(&m);
    }
    CHECK(ok);
    /* pixel 175 chi o core 0; pixel 256 chi o core 1 (axon 80) */
    model_init(&m);
    one_pixel(img, 175, 255);
    input_map_image(&m, &meta, &cfg, img, MNIST_PIXELS, 0);
    CHECK_EQ(m.ticks[0].len, 1);
    CHECK(has_packet(&m, 0, 0, 0, 175));
    model_free(&m);
    model_init(&m);
    one_pixel(img, 256, 255);
    input_map_image(&m, &meta, &cfg, img, MNIST_PIXELS, 0);
    CHECK_EQ(m.ticks[0].len, 1);
    CHECK(has_packet(&m, 0, 1, 0, 80));
    model_free(&m);
}

/* Nguong: 127 khong ban, 128 ban. */
static void test_threshold(void)
{
    ranc_config cfg;
    ranc_model_meta meta;
    ranc_model m;
    uint8_t img[MNIST_PIXELS];
    ranc_config_default(&cfg);
    model_meta_config1(&meta);
    model_init(&m);
    one_pixel(img, 10, 127);
    CHECK_EQ(input_map_image(&m, &meta, &cfg, img, MNIST_PIXELS, 0), RANC_OK);
    CHECK_EQ(model_num_packets(&m), 0);
    one_pixel(img, 10, 128);
    CHECK_EQ(input_map_image(&m, &meta, &cfg, img, MNIST_PIXELS, 0), RANC_OK);
    CHECK_EQ(model_num_packets(&m), 1);
    CHECK(has_packet(&m, 0, 0, 0, 10));
    model_free(&m);
}

/* Anh k o tick k, cac anh khong tron vao nhau. */
static void test_image_k_at_tick_k(void)
{
    ranc_config cfg;
    ranc_model_meta meta;
    ranc_model m;
    uint8_t imgs[3 * MNIST_PIXELS];
    ranc_config_default(&cfg);
    model_meta_config1(&meta);
    model_init(&m);
    one_pixel(imgs + 0 * MNIST_PIXELS, 0, 255);    /* core 0 axon 0 */
    one_pixel(imgs + 1 * MNIST_PIXELS, 400, 255);  /* core 1 axon 224, core 2 axon 48 */
    one_pixel(imgs + 2 * MNIST_PIXELS, 783, 255);  /* core 3 axon 255 */
    CHECK_EQ(input_map_images(&m, &meta, &cfg, imgs, MNIST_PIXELS, 3, 0), RANC_OK);
    CHECK_EQ(m.num_ticks, 3);
    CHECK_EQ(m.ticks[0].len, 1);
    CHECK(has_packet(&m, 0, 0, 0, 0));
    CHECK_EQ(m.ticks[1].len, 2);
    CHECK(has_packet(&m, 1, 1, 0, 224));
    CHECK(has_packet(&m, 1, 2, 0, 48));
    CHECK_EQ(m.ticks[2].len, 1);
    CHECK(has_packet(&m, 2, 3, 0, 255));
    model_free(&m);
}

/* Loi -> ma am, model giu nguyen. */
static void test_errors_keep_model(void)
{
    ranc_config cfg;
    ranc_model_meta meta, bad;
    ranc_model m;
    uint8_t img[MNIST_PIXELS];
    ranc_config_default(&cfg);
    model_meta_config1(&meta);
    model_init(&m);
    memset(img, 255, sizeof(img));
    CHECK_EQ(input_map_image(&m, &meta, &cfg, img, MNIST_PIXELS, 0), RANC_OK);

    bad = meta;
    bad.slice_end[3] = 785;                       /* vuot 784 pixel */
    CHECK_EQ(input_map_image(&m, &bad, &cfg, img, MNIST_PIXELS, 1), RANC_ERR_RANGE);
    bad = meta;
    bad.slice_end[0] = 257;                       /* dai 257 > A = 256 */
    CHECK_EQ(input_map_image(&m, &bad, &cfg, img, MNIST_PIXELS, 1), RANC_ERR_RANGE);
    bad = meta;
    bad.num_slices = 5;                           /* core (4,0) ngoai luoi 4x3 */
    bad.slice_start[4] = 0;
    bad.slice_end[4] = 10;
    CHECK_EQ(input_map_image(&m, &bad, &cfg, img, MNIST_PIXELS, 1), RANC_ERR_RANGE);
    CHECK_EQ(input_map_image(&m, &meta, &cfg, img, MNIST_PIXELS, UINT32_MAX),
             RANC_ERR_RANGE);
    CHECK_EQ(input_map_image(NULL, &meta, &cfg, img, MNIST_PIXELS, 0), RANC_ERR_ARG);
    CHECK_EQ(input_map_image(&m, &meta, &cfg, NULL, MNIST_PIXELS, 0), RANC_ERR_ARG);

    CHECK_EQ(m.num_ticks, 1);
    CHECK_EQ(model_num_packets(&m), 1024);
    model_free(&m);
}

#define IDX_IMG "build/test_idx_images.bin"
#define IDX_LBL "build/test_idx_labels.bin"

static void put_be32(FILE *fp, uint32_t v)
{
    fputc((int)(v >> 24) & 0xFF, fp);
    fputc((int)(v >> 16) & 0xFF, fp);
    fputc((int)(v >> 8) & 0xFF, fp);
    fputc((int)v & 0xFF, fp);
}

/* File IDX nho: 3 anh 2 x 2, pixel = 10*k + i; 3 nhan 7, 8, 9. */
static void test_load_idx(void)
{
    FILE *fp;
    uint8_t *px = NULL;
    uint32_t num_px = 0, i;
    uint8_t lbl[2] = {0, 0};

    fp = fopen(IDX_IMG, "wb");
    CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    put_be32(fp, 2051u);
    put_be32(fp, 3u);
    put_be32(fp, 2u);
    put_be32(fp, 2u);
    for (i = 0; i < 12; i++) {
        fputc((int)((i / 4) * 10 + i % 4), fp);
    }
    fclose(fp);
    fp = fopen(IDX_LBL, "wb");
    CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    put_be32(fp, 2049u);
    put_be32(fp, 3u);
    fputc(7, fp);
    fputc(8, fp);
    fputc(9, fp);
    fclose(fp);

    CHECK_EQ(input_map_load_idx(IDX_IMG, 1, 2, &px, &num_px), RANC_OK);
    CHECK_EQ(num_px, 4);
    if (px != NULL) {
        CHECK_EQ(px[0], 10);
        CHECK_EQ(px[3], 13);
        CHECK_EQ(px[4], 20);
        CHECK_EQ(px[7], 23);
    }
    free(px);
    CHECK_EQ(input_map_load_idx_labels(IDX_LBL, 1, 2, lbl), RANC_OK);
    CHECK_EQ(lbl[0], 8);
    CHECK_EQ(lbl[1], 9);

    /* loi */
    px = NULL;
    CHECK_EQ(input_map_load_idx(IDX_IMG, 2, 2, &px, &num_px), RANC_ERR_RANGE);
    CHECK_EQ(input_map_load_idx(IDX_IMG, 0, 0, &px, &num_px), RANC_ERR_RANGE);
    CHECK_EQ(input_map_load_idx(IDX_LBL, 0, 1, &px, &num_px), RANC_ERR_RANGE);
    CHECK_EQ(input_map_load_idx("build/khong_co.idx", 0, 1, &px, &num_px),
             RANC_ERR_IO);
    CHECK_EQ(input_map_load_idx(IDX_IMG, 0, 1, NULL, &num_px), RANC_ERR_ARG);
    CHECK(px == NULL);
    remove(IDX_IMG);
    remove(IDX_LBL);
}

int main(void)
{
    printf("test_input_map\n");
    RUN(test_config1_slices);
    RUN(test_full_image);
    RUN(test_last_pixel);
    RUN(test_overlap);
    RUN(test_threshold);
    RUN(test_image_k_at_tick_k);
    RUN(test_errors_keep_model);
    RUN(test_load_idx);
    return TEST_RESULT();
}
