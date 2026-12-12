#ifndef RANC_CSRAM_ROW_H
#define RANC_CSRAM_ROW_H

#include <stdint.h>

#include "bitvec.h"
#include "ranc_config.h"

/* Gioi han de struct co kich thuoc co dinh (ranc_config_validate kiem tra). */
#define RANC_MAX_AXONS   1024u
#define RANC_MAX_WEIGHTS 16u
/* Dong dai nhat co the: A + 32*(5+W) + 1 + 2*32 + log2(A) + log2(T) */
#define RANC_MAX_ROW_BITS (RANC_MAX_AXONS + 32u * (5u + RANC_MAX_WEIGHTS) + 1u + 64u + 64u)

/* Du lieu cua 1 neuron = 1 dong CSRAM, da giai ma.
 *
 * Bo cuc bit trong dong (bit 0 truoc), b = cfg->bits:
 *   conn[A] | v | v_reset | leak | th_pos | th_neg      (moi truong b bit)
 *   | weights[W] (moi trong so b bit) | reset_mode (1)
 *   | dx | dy (b bit) | dst_axon (log2 A) | dst_tick (log2 T)
 * Mac dinh: 256 + 5*9 + 4*9 + 1 + 2*9 + 8 + 4 = 368 bit.
 * Cac truong co dau luu dang bu 2 trong b bit. */
typedef struct {
    uint64_t conn[BITVEC_WORDS(RANC_MAX_AXONS)]; /* bit i = noi voi axon i */
    int32_t v;          /* current_potential */
    int32_t v_reset;    /* reset_potential */
    int32_t leak;
    int32_t th_pos;     /* positive_threshold */
    int32_t th_neg;     /* negative_threshold */
    int32_t weights[RANC_MAX_WEIGHTS];
    uint32_t reset_mode; /* 0 = gan V = v_reset, 1 = tru nguong */
    int32_t dx;          /* destination_core_offset */
    int32_t dy;
    uint32_t dst_axon;   /* destination_axon (hoac cong output bus) */
    uint32_t dst_tick;   /* destination_tick */
} csram_row_t;

/* Dong mac dinh (dong khong dung): th_pos = 1, moi truong khac = 0,
 * khong co connection -> khong bao gio ban. */
void csram_row_default(csram_row_t *r);

/* 1 neu v vua 'bits' bit co dau: [-2^(bits-1), 2^(bits-1) - 1]. */
int csram_fits_signed(int64_t v, uint32_t bits);

/* 1 neu v vua 'bits' bit khong dau: [0, 2^bits - 1]. */
int csram_fits_unsigned(int64_t v, uint32_t bits);

/* Kiem tra moi truong vua do rong bit cua cfg. RANC_OK hoac RANC_ERR_RANGE. */
int csram_row_check(const ranc_config *cfg, const csram_row_t *r);

/* Ma hoa r vao dst (csram_row_bits(cfg) bit, BITVEC_WORDS(...) word).
 * Loi (RANC_ERR_RANGE / RANC_ERR_ARG) -> dst giu nguyen. */
int csram_row_encode(const ranc_config *cfg, const csram_row_t *r,
                     uint64_t *dst);

/* Giai ma src vao r. */
int csram_row_decode(const ranc_config *cfg, const uint64_t *src,
                     csram_row_t *r);

#endif
