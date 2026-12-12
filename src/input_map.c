#include "input_map.h"
#include "ranc_status.h"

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
