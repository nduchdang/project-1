#ifndef RANC_BITVEC_H
#define RANC_BITVEC_H

#include <stddef.h>
#include <stdint.h>

/* Tien ich vector bit dung mang uint64_t, bit i nam o word i/64. */

#define BITVEC_WORDS(nbits) (((size_t)(nbits) + 63u) / 64u)

static inline int bitvec_get(const uint64_t *v, size_t i)
{
    return (int)((v[i / 64u] >> (i % 64u)) & 1u);
}

static inline void bitvec_set(uint64_t *v, size_t i, int value)
{
    uint64_t mask = (uint64_t)1u << (i % 64u);
    if (value) {
        v[i / 64u] |= mask;
    } else {
        v[i / 64u] &= ~mask;
    }
}

/* So bit 1 trong 'words' word. */
static inline uint32_t bitvec_popcount(const uint64_t *v, size_t words)
{
    uint32_t n = 0;
    size_t i;
    for (i = 0; i < words; i++) {
        uint64_t w = v[i];
        while (w != 0) {
            w &= w - 1u;
            n++;
        }
    }
    return n;
}

/* So bit 1 trong doan [from, to). */
static inline uint32_t bitvec_popcount_range(const uint64_t *v, size_t from,
                                             size_t to)
{
    uint32_t n = 0;
    size_t i;
    for (i = from; i < to; i++) {
        n += (uint32_t)bitvec_get(v, i);
    }
    return n;
}

/* Doc 'width' bit (<= 32) bat dau tu bit 'off'. */
static inline uint32_t bitvec_get_bits(const uint64_t *v, size_t off,
                                       uint32_t width)
{
    uint32_t r = 0;
    uint32_t k;
    for (k = 0; k < width; k++) {
        r |= (uint32_t)bitvec_get(v, off + k) << k;
    }
    return r;
}

/* Ghi 'width' bit thap (<= 32) cua 'value' vao vi tri bat dau tu bit 'off'. */
static inline void bitvec_put_bits(uint64_t *v, size_t off, uint32_t width,
                                   uint32_t value)
{
    uint32_t k;
    for (k = 0; k < width; k++) {
        bitvec_set(v, off + k, (int)((value >> k) & 1u));
    }
}

#endif
