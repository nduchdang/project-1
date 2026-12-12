#include "scheduler.h"
#include "bitvec.h"
#include "ranc_status.h"

#include <stdlib.h>
#include <string.h>

int sched_init(scheduler *s, const ranc_config *cfg, profiler_t *prof,
               uint32_t core_id)
{
    if (s == NULL || cfg == NULL) {
        return RANC_ERR_ARG;
    }
    memset(s, 0, sizeof(*s));
    if (cfg->max_tick_offset < 2 || cfg->num_axons == 0) {
        return RANC_ERR_RANGE;
    }
    s->num_slots = cfg->max_tick_offset;
    s->num_axons = cfg->num_axons;
    s->slot_words = (uint32_t)BITVEC_WORDS(cfg->num_axons);
    s->curr = s->num_slots - 1u;
    s->slots = (uint64_t *)calloc((size_t)s->num_slots * s->slot_words,
                                  sizeof(uint64_t));
    if (s->slots == NULL) {
        return RANC_ERR_CAPACITY;
    }
    s->prof = prof;
    s->core_id = core_id;
    return RANC_OK;
}

void sched_free(scheduler *s)
{
    if (s == NULL) {
        return;
    }
    free(s->slots);
    memset(s, 0, sizeof(*s));
}

static uint64_t *slot_ptr(scheduler *s, uint32_t slot)
{
    return s->slots + (size_t)slot * s->slot_words;
}

void sched_advance(scheduler *s)
{
    if (s != NULL && s->num_slots != 0) {
        s->curr = (s->curr + 1u) % s->num_slots;
    }
}

int sched_write(scheduler *s, uint32_t axon, uint32_t d)
{
    uint64_t *word;
    int rc;
    if (s == NULL || s->slots == NULL) {
        return RANC_ERR_ARG;
    }
    if (axon >= s->num_axons || d >= s->num_slots) {
        return RANC_ERR_RANGE;
    }
    if (d == s->num_slots - 1u) {
        return SCHED_DROP_CURRENT;
    }
    word = slot_ptr(s, (s->curr + 1u + d) % s->num_slots);
    if (bitvec_get(word, axon)) {
        return SCHED_DROP_DUP;
    }
    bitvec_set(word, axon, 1);
    rc = prof_event(s->prof, s->core_id, PROF_SCHED_WRITE, 1u);
    return rc < 0 ? rc : SCHED_WRITTEN;
}

int sched_read_current(scheduler *s, uint64_t *out)
{
    if (s == NULL || s->slots == NULL || out == NULL) {
        return RANC_ERR_ARG;
    }
    memcpy(out, slot_ptr(s, s->curr), (size_t)s->slot_words * sizeof(uint64_t));
    return prof_event(s->prof, s->core_id, PROF_SCHED_READ, s->num_axons);
}

int sched_clear_current(scheduler *s)
{
    if (s == NULL || s->slots == NULL) {
        return RANC_ERR_ARG;
    }
    memset(slot_ptr(s, s->curr), 0, (size_t)s->slot_words * sizeof(uint64_t));
    return prof_event(s->prof, s->core_id, PROF_SCHED_CLEAR, s->num_axons);
}
