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

#endif
