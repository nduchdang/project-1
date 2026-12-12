#ifndef RANC_SCHEDULER_H
#define RANC_SCHEDULER_H

#include <stdint.h>

#include "profiler.h"
#include "ranc_config.h"

/* Vong T word (mac dinh 16), moi word A bit (mot bit / axon).
 * curr bat dau o T-1 (= 15), nen sau advance() dau tien curr = 0. */
typedef struct {
    uint32_t num_slots;   /* T */
    uint32_t num_axons;   /* A */
    uint32_t slot_words;  /* so uint64_t moi word */
    uint32_t curr;
    uint64_t *slots;      /* [num_slots * slot_words] */
    profiler_t *prof;       /* co the NULL */
    uint32_t core_id;
} scheduler;

/* Ket qua sched_write (>= 0); loi tham so tra ma RANC_ERR_* (< 0). */
typedef enum {
    SCHED_WRITTEN      = 0, /* da dat bit */
    SCHED_DROP_CURRENT = 1, /* d = T-1: roi vao word dang xu ly -> bo */
    SCHED_DROP_DUP     = 2  /* bit da = 1 -> bo, khong ghi */
} sched_write_result;

int  sched_init(scheduler *s, const ranc_config *cfg, profiler_t *prof,
                uint32_t core_id);
void sched_free(scheduler *s);

/* curr = (curr + 1) % T. */
void sched_advance(scheduler *s);

/* Ghi spike cho 'axon' vao word (curr + 1 + d) % T, d trong [0, T-1]. */
int sched_write(scheduler *s, uint32_t axon, uint32_t d);

/* Sao chep word hien tai ra 'out' (slot_words word), co dem SCHED_READ. */
int sched_read_current(scheduler *s, uint64_t *out);

/* Xoa word hien tai, co dem SCHED_CLEAR. */
int sched_clear_current(scheduler *s);

#endif
