#include "input_map.h"
#include "ranc_status.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void model_meta_config1(ranc_model_meta *meta)
{
    uint32_t j;
    if (meta == NULL) {
        return;
    }
    memset(meta, 0, sizeof(*meta));
    meta->num_slices = 4;
    for (j = 0; j < 4; j++) {
        meta->slice_start[j] = 176u * j;
        meta->slice_end[j] = 176u * j + 256u;
    }
    meta->num_classes = 10;
    meta->pooling_step = 10;
}

static int check_meta(const ranc_model_meta *meta, const ranc_config *cfg,
                      uint32_t num_px)
{
    uint32_t j;
    if (meta->num_slices == 0 || meta->num_slices > RANC_MAX_SLICES ||
        meta->num_slices > cfg->num_cores_x) {
        return RANC_ERR_RANGE; /* lat j -> core (j, 0) phai nam trong luoi */
    }
    for (j = 0; j < meta->num_slices; j++) {
        uint32_t s = meta->slice_start[j], e = meta->slice_end[j];
        if (e <= s || e > num_px || e - s > cfg->num_axons) {
            return RANC_ERR_RANGE;
        }
    }
    return RANC_OK;
}

/* Tra m ve dung trang thai da ghi nho (so tick, do dai cac tick). */
static void rollback(ranc_model *m, uint32_t old_ticks, const uint32_t *old_len,
                     uint32_t first, uint32_t last)
{
    uint32_t t;
    for (t = first; t <= last && t < m->num_ticks; t++) {
        if (t < old_ticks) {
            m->ticks[t].len = old_len[t - first];
        } else {
            free(m->ticks[t].items);
            memset(&m->ticks[t], 0, sizeof(m->ticks[t]));
        }
    }
    if (m->num_ticks > old_ticks) {
        m->num_ticks = old_ticks; /* phan mang thua sau num_ticks khong dung den */
    }
}

static int add_image(ranc_model *m, const ranc_model_meta *meta,
                     const uint8_t *px, uint32_t tick)
{
    uint32_t j, i;
    int rc;
    for (j = 0; j < meta->num_slices; j++) {
        for (i = 0; i < meta->slice_end[j] - meta->slice_start[j]; i++) {
            if (px[meta->slice_start[j] + i] >= INPUT_SPIKE_THRESHOLD) {
                ranc_in_packet p;
                p.x = j;
                p.y = 0;
                p.axon = i;
                p.tick = 0;
                rc = model_add_packet(m, tick, &p);
                if (rc != RANC_OK) {
                    return rc;
                }
            }
        }
    }
    return RANC_OK;
}

int input_map_images(ranc_model *m, const ranc_model_meta *meta,
                     const ranc_config *cfg, const uint8_t *images,
                     uint32_t num_px, uint32_t n, uint32_t first_tick)
{
    uint32_t *old_len;
    uint32_t old_ticks, k;
    int rc;

    if (m == NULL || meta == NULL || cfg == NULL || images == NULL) {
        return RANC_ERR_ARG;
    }
    if (n == 0) {
        return RANC_OK;
    }
    if (first_tick > UINT32_MAX - n) {
        return RANC_ERR_RANGE;
    }
    rc = check_meta(meta, cfg, num_px);
    if (rc != RANC_OK) {
        return rc;
    }
    old_ticks = m->num_ticks;
    old_len = (uint32_t *)calloc(n, sizeof(uint32_t));
    if (old_len == NULL) {
        return RANC_ERR_CAPACITY;
    }
    for (k = 0; k < n; k++) {
        uint32_t t = first_tick + k;
        old_len[k] = t < m->num_ticks ? m->ticks[t].len : 0u;
    }
    for (k = 0; k < n; k++) {
        rc = add_image(m, meta, images + (size_t)k * num_px, first_tick + k);
        if (rc != RANC_OK) {
            rollback(m, old_ticks, old_len, first_tick, first_tick + n - 1u);
            break;
        }
    }
    free(old_len);
    return rc;
}

int input_map_image(ranc_model *m, const ranc_model_meta *meta,
                    const ranc_config *cfg, const uint8_t *px, uint32_t num_px,
                    uint32_t tick)
{
    return input_map_images(m, meta, cfg, px, num_px, 1u, tick);
}

/* So nguyen 32 bit big-endian (dinh dang IDX). */
static int read_be32(FILE *fp, uint32_t *v)
{
    unsigned char b[4];
    if (fread(b, 1, 4, fp) != 4) {
        return 0;
    }
    *v = ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
         ((uint32_t)b[2] << 8) | (uint32_t)b[3];
    return 1;
}

/* Mo file IDX, kiem tra magic, tra so muc va kich thuoc moi muc. */
static int idx_open(const char *path, uint32_t magic, FILE **out,
                    uint32_t *count, uint32_t *item_size)
{
    FILE *fp;
    uint32_t m = 0, rows = 0, cols = 0;
    if (path == NULL || out == NULL) {
        return RANC_ERR_ARG;
    }
    fp = fopen(path, "rb");
    if (fp == NULL) {
        return RANC_ERR_IO;
    }
    if (!read_be32(fp, &m) || m != magic || !read_be32(fp, count)) {
        fclose(fp);
        return RANC_ERR_RANGE;
    }
    *item_size = 1;
    if (magic == 2051u) { /* anh: them so hang, so cot */
        if (!read_be32(fp, &rows) || !read_be32(fp, &cols) ||
            rows == 0 || cols == 0 || rows > 4096u || cols > 4096u) {
            fclose(fp);
            return RANC_ERR_RANGE;
        }
        *item_size = rows * cols;
    }
    *out = fp;
    return RANC_OK;
}

static int idx_read(const char *path, uint32_t magic, uint32_t first,
                    uint32_t n, uint8_t *buf, uint32_t *item_size)
{
    FILE *fp = NULL;
    uint32_t count = 0;
    long header = magic == 2051u ? 16L : 8L;
    int rc = idx_open(path, magic, &fp, &count, item_size);
    if (rc != RANC_OK) {
        return rc;
    }
    if (n == 0 || first >= count || n > count - first) {
        fclose(fp);
        return RANC_ERR_RANGE;
    }
    if (buf != NULL) {
        if (fseek(fp, header + (long)first * (long)*item_size, SEEK_SET) != 0 ||
            fread(buf, *item_size, n, fp) != n) {
            fclose(fp);
            return RANC_ERR_IO;
        }
    }
    fclose(fp);
    return RANC_OK;
}

int input_map_load_idx(const char *path, uint32_t first, uint32_t n,
                       uint8_t **px, uint32_t *num_px)
{
    uint32_t size = 0;
    uint8_t *buf;
    int rc;
    if (px == NULL || num_px == NULL) {
        return RANC_ERR_ARG;
    }
    rc = idx_read(path, 2051u, first, n, NULL, &size); /* chi kiem tra */
    if (rc != RANC_OK) {
        return rc;
    }
    buf = (uint8_t *)malloc((size_t)size * n);
    if (buf == NULL) {
        return RANC_ERR_CAPACITY;
    }
    rc = idx_read(path, 2051u, first, n, buf, &size);
    if (rc != RANC_OK) {
        free(buf);
        return rc;
    }
    *px = buf;
    *num_px = size;
    return RANC_OK;
}

int input_map_load_idx_labels(const char *path, uint32_t first, uint32_t n,
                              uint8_t *labels)
{
    uint32_t size = 0;
    if (labels == NULL) {
        return RANC_ERR_ARG;
    }
    return idx_read(path, 2049u, first, n, labels, &size);
}
