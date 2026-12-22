#include "core_sram.h"
#include "bitvec.h"
#include "ranc_status.h"

#include <stdlib.h>
#include <string.h>

uint32_t core_sram_max_rows(const ranc_config *cfg)
{
    return ranc_config_sram_rows(cfg);
}

int core_sram_init(core_sram *s, const ranc_config *cfg, profiler_t *prof,
                   uint32_t core_id)
{
    if (s == NULL || cfg == NULL) {
        return RANC_ERR_ARG;
    }
    memset(s, 0, sizeof(*s));
    s->row_bits = csram_row_bits(cfg);
    s->row_words = (uint32_t)BITVEC_WORDS(s->row_bits);
    s->num_rows = core_sram_max_rows(cfg);
    if (s->num_rows == 0) {
        return RANC_ERR_CAPACITY;
    }
    s->data = (uint64_t *)calloc((size_t)s->num_rows * s->row_words,
                                 sizeof(uint64_t));
    if (s->data == NULL) {
        return RANC_ERR_CAPACITY;
    }
    s->prof = prof;
    s->core_id = core_id;
    return RANC_OK;
}

void core_sram_free(core_sram *s)
{
    if (s == NULL) {
        return;
    }
    free(s->data);
    memset(s, 0, sizeof(*s));
}

uint64_t *core_sram_row_mut(core_sram *s, uint32_t row)
{
    if (s == NULL || s->data == NULL || row >= s->num_rows) {
        return NULL;
    }
    return s->data + (size_t)row * s->row_words;
}

int core_sram_read(core_sram *s, uint32_t row, uint64_t *out)
{
    const uint64_t *src;
    if (out == NULL) {
        return RANC_ERR_ARG;
    }
    src = core_sram_row_mut(s, row);
    if (src == NULL) {
        return s == NULL ? RANC_ERR_ARG : RANC_ERR_RANGE;
    }
    memcpy(out, src, (size_t)s->row_words * sizeof(uint64_t));
    return prof_event(s->prof, s->core_id, PROF_SRAM_READ, s->row_bits);
}

int core_sram_write(core_sram *s, uint32_t row, const uint64_t *in)
{
    uint64_t *dst;
    if (in == NULL) {
        return RANC_ERR_ARG;
    }
    dst = core_sram_row_mut(s, row);
    if (dst == NULL) {
        return s == NULL ? RANC_ERR_ARG : RANC_ERR_RANGE;
    }
    memcpy(dst, in, (size_t)s->row_words * sizeof(uint64_t));
    return prof_event(s->prof, s->core_id, PROF_SRAM_WRITE, s->row_bits);
}

/* So bit 1 cua mask; 0 neu mask rong hoac co bit ngoai row_bits. */
static uint32_t mask_bits(const core_sram *s, const uint64_t *mask)
{
    uint32_t used = s->row_bits % 64u;
    if (used != 0 && (mask[s->row_words - 1u] >> used) != 0) {
        return 0;
    }
    return bitvec_popcount(mask, s->row_words);
}

/* dst nhan cac bit cua src o vi tri mask = 1. */
static void copy_masked(uint64_t *dst, const uint64_t *src,
                        const uint64_t *mask, uint32_t words)
{
    uint32_t i;
    for (i = 0; i < words; i++) {
        dst[i] = (dst[i] & ~mask[i]) | (src[i] & mask[i]);
    }
}

int core_sram_read_masked(core_sram *s, uint32_t row, const uint64_t *mask,
                          uint64_t *out)
{
    const uint64_t *src = core_sram_row_mut(s, row);
    uint32_t n;
    if (s == NULL || mask == NULL || out == NULL) {
        return RANC_ERR_ARG;
    }
    if (src == NULL || (n = mask_bits(s, mask)) == 0) {
        return RANC_ERR_RANGE;
    }
    copy_masked(out, src, mask, s->row_words);
    return prof_event(s->prof, s->core_id, PROF_SRAM_READ, n);
}

int core_sram_write_masked(core_sram *s, uint32_t row, const uint64_t *mask,
                           const uint64_t *in)
{
    uint64_t *dst = core_sram_row_mut(s, row);
    uint32_t n;
    if (s == NULL || mask == NULL || in == NULL) {
        return RANC_ERR_ARG;
    }
    if (dst == NULL || (n = mask_bits(s, mask)) == 0) {
        return RANC_ERR_RANGE;
    }
    copy_masked(dst, in, mask, s->row_words);
    return prof_event(s->prof, s->core_id, PROF_SRAM_WRITE, n);
}

int core_sram_write_bits(core_sram *s, uint32_t row, uint32_t off,
                         uint32_t width, uint32_t value)
{
    uint64_t *dst = core_sram_row_mut(s, row);
    if (dst == NULL) {
        return s == NULL ? RANC_ERR_ARG : RANC_ERR_RANGE;
    }
    if (width == 0 || width > 32u || off > s->row_bits ||
        width > s->row_bits - off) {
        return RANC_ERR_RANGE;
    }
    bitvec_put_bits(dst, off, width, value);
    return prof_event(s->prof, s->core_id, PROF_SRAM_WRITE, width);
}
