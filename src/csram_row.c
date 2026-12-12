#include "csram_row.h"
#include "ranc_status.h"

#include <string.h>

void csram_row_default(csram_row_t *r)
{
    if (r == NULL) {
        return;
    }
    memset(r, 0, sizeof(*r));
    r->th_pos = 1;
}

int csram_fits_signed(int64_t v, uint32_t bits)
{
    int64_t lo, hi;
    if (bits == 0 || bits > 32) {
        return 0;
    }
    lo = -((int64_t)1 << (bits - 1));
    hi = ((int64_t)1 << (bits - 1)) - 1;
    return v >= lo && v <= hi;
}

int csram_fits_unsigned(int64_t v, uint32_t bits)
{
    if (bits > 32) {
        return 0;
    }
    return v >= 0 && v <= (((int64_t)1 << bits) - 1);
}

/* Bang cac truong so: con tro vao r + do rong + co dau hay khong. */
typedef struct {
    int32_t *sval;   /* truong co dau (NULL neu khong dau) */
    uint32_t *uval;  /* truong khong dau */
    uint32_t width;
} field_ref;

static uint32_t build_fields(const ranc_config *cfg, csram_row_t *r,
                             field_ref *f)
{
    uint32_t n = 0, w, b = cfg->bits;
    int32_t *sig[5];
    uint32_t i;
    sig[0] = &r->v;
    sig[1] = &r->v_reset;
    sig[2] = &r->leak;
    sig[3] = &r->th_pos;
    sig[4] = &r->th_neg;
    for (i = 0; i < 5; i++) {
        f[n].sval = sig[i]; f[n].uval = NULL; f[n].width = b; n++;
    }
    for (w = 0; w < cfg->num_weights; w++) {
        f[n].sval = &r->weights[w]; f[n].uval = NULL; f[n].width = b; n++;
    }
    f[n].sval = NULL; f[n].uval = &r->reset_mode; f[n].width = 1; n++;
    f[n].sval = &r->dx; f[n].uval = NULL; f[n].width = b; n++;
    f[n].sval = &r->dy; f[n].uval = NULL; f[n].width = b; n++;
    f[n].sval = NULL; f[n].uval = &r->dst_axon;
    f[n].width = ranc_ceil_log2(cfg->num_axons); n++;
    f[n].sval = NULL; f[n].uval = &r->dst_tick;
    f[n].width = ranc_ceil_log2(cfg->max_tick_offset); n++;
    return n;
}

#define MAX_FIELDS (5u + RANC_MAX_WEIGHTS + 5u)

static int cfg_ok(const ranc_config *cfg)
{
    return cfg != NULL && cfg->num_axons > 0 &&
           cfg->num_axons <= RANC_MAX_AXONS &&
           cfg->num_weights <= RANC_MAX_WEIGHTS &&
           cfg->bits >= 1 && cfg->bits <= 32;
}

int csram_row_check(const ranc_config *cfg, const csram_row_t *r)
{
    field_ref f[MAX_FIELDS];
    csram_row_t tmp;
    uint32_t i, n;
    if (!cfg_ok(cfg) || r == NULL) {
        return RANC_ERR_ARG;
    }
    tmp = *r;
    n = build_fields(cfg, &tmp, f);
    for (i = 0; i < n; i++) {
        if (f[i].sval != NULL ? !csram_fits_signed(*f[i].sval, f[i].width)
                              : !csram_fits_unsigned(*f[i].uval, f[i].width)) {
            return RANC_ERR_RANGE;
        }
    }
    /* dst_axon / dst_tick con phai nho hon A / T */
    if (r->dst_axon >= (uint32_t)1u << ranc_ceil_log2(cfg->num_axons) ||
        r->dst_tick >= cfg->max_tick_offset) {
        return RANC_ERR_RANGE;
    }
    return RANC_OK;
}

int csram_row_encode(const ranc_config *cfg, const csram_row_t *r,
                     uint64_t *dst)
{
    uint64_t buf[BITVEC_WORDS(RANC_MAX_ROW_BITS)];
    field_ref f[MAX_FIELDS];
    csram_row_t tmp;
    uint32_t i, n, row_bits;
    size_t off = 0;
    int rc;

    if (dst == NULL) {
        return RANC_ERR_ARG;
    }
    rc = csram_row_check(cfg, r);
    if (rc != RANC_OK) {
        return rc;
    }
    row_bits = csram_row_bits(cfg);
    if (BITVEC_WORDS(row_bits) > sizeof(buf) / sizeof(buf[0])) {
        return RANC_ERR_RANGE;
    }
    memset(buf, 0, sizeof(buf));
    for (i = 0; i < cfg->num_axons; i++) {
        bitvec_set(buf, off + i, bitvec_get(r->conn, i));
    }
    off += cfg->num_axons;
    tmp = *r;
    n = build_fields(cfg, &tmp, f);
    for (i = 0; i < n; i++) {
        uint32_t raw = f[i].sval != NULL ? (uint32_t)*f[i].sval : *f[i].uval;
        bitvec_put_bits(buf, off, f[i].width, raw);
        off += f[i].width;
    }
    memcpy(dst, buf, BITVEC_WORDS(row_bits) * sizeof(uint64_t));
    return RANC_OK;
}

static int32_t sign_extend(uint32_t raw, uint32_t width)
{
    if (width == 0 || width >= 32) {
        int32_t out; /* 32 bit: chep nguyen mau bit (bu 2) */
        memcpy(&out, &raw, sizeof(out));
        return out;
    }
    if (raw & ((uint32_t)1u << (width - 1u))) {
        return (int32_t)((int64_t)raw - ((int64_t)1 << width));
    }
    return (int32_t)raw;
}

int csram_row_decode(const ranc_config *cfg, const uint64_t *src,
                     csram_row_t *r)
{
    field_ref f[MAX_FIELDS];
    uint32_t i, n;
    size_t off = 0;
    if (!cfg_ok(cfg) || src == NULL || r == NULL) {
        return RANC_ERR_ARG;
    }
    memset(r, 0, sizeof(*r));
    for (i = 0; i < cfg->num_axons; i++) {
        bitvec_set(r->conn, i, bitvec_get(src, off + i));
    }
    off += cfg->num_axons;
    n = build_fields(cfg, r, f);
    for (i = 0; i < n; i++) {
        uint32_t raw = bitvec_get_bits(src, off, f[i].width);
        if (f[i].sval != NULL) {
            *f[i].sval = sign_extend(raw, f[i].width);
        } else {
            *f[i].uval = raw;
        }
        off += f[i].width;
    }
    return RANC_OK;
}
