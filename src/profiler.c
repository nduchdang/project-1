#include "profiler.h"
#include "ranc_status.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

static const char *const EV_NAMES[PROF_NUM_EVENTS] = {
    "SRAM_READ", "SRAM_WRITE", "SCHED_READ", "SCHED_WRITE", "SCHED_CLEAR",
    "OP_AND", "OP_ADD", "PKT_SEND", "PKT_HOP", "PKT_DELIVER"
};

static int ev_ok(prof_ev ev)
{
    return (int)ev >= 0 && ev < PROF_NUM_EVENTS;
}

const char *prof_ev_name(prof_ev ev)
{
    return ev_ok(ev) ? EV_NAMES[ev] : "UNKNOWN";
}

double bits_to_bytes(uint64_t bits)
{
    return (double)bits / 8.0;
}

int prof_init(profiler_t *p, uint32_t num_cores)
{
    size_t n;
    if (p == NULL) {
        return RANC_OK;
    }
    memset(p, 0, sizeof(*p));
    if (num_cores == 0) {
        return RANC_ERR_ARG;
    }
    n = (size_t)num_cores * PROF_NUM_EVENTS;
    p->count = (uint64_t *)calloc(n, sizeof(uint64_t));
    p->bits = (uint64_t *)calloc(n, sizeof(uint64_t));
    p->calls = (uint64_t *)calloc((size_t)num_cores * PROF_NUM_CALLS,
                                  sizeof(uint64_t));
    p->cycles = (uint64_t *)calloc((size_t)num_cores * PROF_NUM_CALLS,
                                   sizeof(uint64_t));
    p->cu_busy = (uint64_t *)calloc(num_cores, sizeof(uint64_t));
    p->tick_cycles = (uint64_t *)calloc(num_cores, sizeof(uint64_t));
    if (p->count == NULL || p->bits == NULL || p->calls == NULL ||
        p->cycles == NULL || p->cu_busy == NULL || p->tick_cycles == NULL) {
        prof_free(p);
        return RANC_ERR_CAPACITY;
    }
    p->num_cores = num_cores;
    return RANC_OK;
}

void prof_free(profiler_t *p)
{
    if (p == NULL) {
        return;
    }
    if (p->events_fp != NULL) {
        fclose(p->events_fp);
    }
    free(p->count);
    free(p->bits);
    free(p->calls);
    free(p->cycles);
    free(p->cu_busy);
    free(p->tick_cycles);
    memset(p, 0, sizeof(*p));
}

int prof_open_events(profiler_t *p, const char *path)
{
    FILE *fp;
    if (p == NULL) {
        return RANC_OK;
    }
    if (path == NULL) {
        return RANC_ERR_ARG;
    }
    fp = fopen(path, "w");
    if (fp == NULL) {
        return RANC_ERR_IO; /* giu nguyen file cu neu co */
    }
    if (p->events_fp != NULL) {
        fclose(p->events_fp);
    }
    p->events_fp = fp;
    fprintf(fp, "tick,core,event,count,bits,bytes\n");
    return RANC_OK;
}

/* Chu ky cua core cham nhat trong tick hien tai. */
static uint64_t slowest_core(const profiler_t *p)
{
    uint64_t m = 0;
    uint32_t c;
    for (c = 0; c < p->num_cores; c++) {
        if (p->tick_cycles[c] > m) {
            m = p->tick_cycles[c];
        }
    }
    return m;
}

void prof_set_tick(profiler_t *p, uint64_t tick)
{
    if (p == NULL) {
        return;
    }
    if (p->tick_cycles != NULL) { /* chot chu ky cua tick vua xong */
        p->done_cycles += slowest_core(p);
        memset(p->tick_cycles, 0, (size_t)p->num_cores * sizeof(uint64_t));
    }
    p->tick = tick;
}

static int record(profiler_t *p, uint32_t core, prof_ev ev, uint64_t count,
                  uint64_t bits)
{
    size_t idx;
    if (p == NULL) {
        return RANC_OK;
    }
    if (!ev_ok(ev) || core >= p->num_cores || p->count == NULL) {
        return RANC_ERR_RANGE; /* loi khong duoc dem */
    }
    idx = (size_t)core * PROF_NUM_EVENTS + (size_t)ev;
    p->count[idx] += count;
    p->bits[idx] += bits;
    if (p->events_fp != NULL) {
        fprintf(p->events_fp,
                "%" PRIu64 ",%" PRIu32 ",%s,%" PRIu64 ",%" PRIu64 ",%.3f\n",
                p->tick, core, EV_NAMES[ev], count, bits, bits_to_bytes(bits));
    }
    return RANC_OK;
}

int prof_event(profiler_t *p, uint32_t core, prof_ev ev, uint64_t bits)
{
    return record(p, core, ev, 1u, bits);
}

int prof_ops(profiler_t *p, uint32_t core, prof_ev ev, uint64_t n_ops,
             uint32_t width_bits)
{
    return record(p, core, ev, n_ops, n_ops * (uint64_t)width_bits);
}

static uint64_t cell(const profiler_t *p, const uint64_t *arr, uint32_t core,
                     prof_ev ev)
{
    if (p == NULL || arr == NULL || !ev_ok(ev) || core >= p->num_cores) {
        return 0;
    }
    return arr[(size_t)core * PROF_NUM_EVENTS + (size_t)ev];
}

uint64_t prof_count(const profiler_t *p, uint32_t core, prof_ev ev)
{
    return p == NULL ? 0u : cell(p, p->count, core, ev);
}

uint64_t prof_bits(const profiler_t *p, uint32_t core, prof_ev ev)
{
    return p == NULL ? 0u : cell(p, p->bits, core, ev);
}

uint64_t prof_total_count(const profiler_t *p, prof_ev ev)
{
    uint64_t total = 0;
    uint32_t c;
    for (c = 0; p != NULL && c < p->num_cores; c++) {
        total += prof_count(p, c, ev);
    }
    return total;
}

uint64_t prof_total_bits(const profiler_t *p, prof_ev ev)
{
    uint64_t total = 0;
    uint32_t c;
    for (c = 0; p != NULL && c < p->num_cores; c++) {
        total += prof_bits(p, c, ev);
    }
    return total;
}

/* ---- giao dich load / compute / store ---- */

static const char *const CALL_NAMES[PROF_NUM_CALLS] = {
    "load", "compute", "store"
};

static int kind_ok(prof_call_kind k)
{
    return (int)k >= 0 && k < PROF_NUM_CALLS;
}

const char *prof_call_name(prof_call_kind kind)
{
    return kind_ok(kind) ? CALL_NAMES[kind] : "unknown";
}

int prof_call(profiler_t *p, uint32_t core, prof_call_kind kind,
              uint64_t cycles)
{
    size_t idx;
    if (p == NULL) {
        return RANC_OK;
    }
    if (!kind_ok(kind) || core >= p->num_cores || p->calls == NULL) {
        return RANC_ERR_RANGE;
    }
    idx = (size_t)core * PROF_NUM_CALLS + (size_t)kind;
    p->calls[idx]++;
    p->cycles[idx] += cycles;
    p->tick_cycles[core] += cycles;
    return RANC_OK;
}

int prof_overhead(profiler_t *p, uint32_t core, uint64_t cycles)
{
    if (p == NULL) {
        return RANC_OK;
    }
    if (core >= p->num_cores || p->tick_cycles == NULL) {
        return RANC_ERR_RANGE;
    }
    p->tick_cycles[core] += cycles;
    return RANC_OK;
}

int prof_cu_busy(profiler_t *p, uint32_t core, uint64_t n)
{
    if (p == NULL) {
        return RANC_OK;
    }
    if (core >= p->num_cores || p->cu_busy == NULL) {
        return RANC_ERR_RANGE;
    }
    p->cu_busy[core] += n;
    return RANC_OK;
}

static uint64_t call_cell(const profiler_t *p, const uint64_t *arr,
                          uint32_t core, prof_call_kind kind)
{
    if (arr == NULL || !kind_ok(kind) || core >= p->num_cores) {
        return 0;
    }
    return arr[(size_t)core * PROF_NUM_CALLS + (size_t)kind];
}

uint64_t prof_calls(const profiler_t *p, uint32_t core, prof_call_kind kind)
{
    return p == NULL ? 0u : call_cell(p, p->calls, core, kind);
}

uint64_t prof_cycles(const profiler_t *p, uint32_t core, prof_call_kind kind)
{
    return p == NULL ? 0u : call_cell(p, p->cycles, core, kind);
}

uint64_t prof_total_calls(const profiler_t *p, prof_call_kind kind)
{
    uint64_t total = 0;
    uint32_t c;
    for (c = 0; p != NULL && c < p->num_cores; c++) {
        total += prof_calls(p, c, kind);
    }
    return total;
}

uint64_t prof_total_cycles(const profiler_t *p, prof_call_kind kind)
{
    uint64_t total = 0;
    uint32_t c;
    for (c = 0; p != NULL && c < p->num_cores; c++) {
        total += prof_cycles(p, c, kind);
    }
    return total;
}

uint64_t prof_total_cu_busy(const profiler_t *p)
{
    uint64_t total = 0;
    uint32_t c;
    for (c = 0; p != NULL && p->cu_busy != NULL && c < p->num_cores; c++) {
        total += p->cu_busy[c];
    }
    return total;
}

uint64_t prof_sim_cycles(const profiler_t *p)
{
    if (p == NULL || p->tick_cycles == NULL) {
        return 0;
    }
    return p->done_cycles + slowest_core(p);
}

int prof_write_summary(const profiler_t *p, const char *path)
{
    FILE *fp;
    int ev;
    if (p == NULL) {
        return RANC_OK;
    }
    if (path == NULL) {
        return RANC_ERR_ARG;
    }
    if (p->events_fp != NULL) {
        fflush(p->events_fp);
    }
    fp = fopen(path, "w");
    if (fp == NULL) {
        return RANC_ERR_IO;
    }
    fprintf(fp, "event,count,bits,bytes\n");
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        uint64_t bits = prof_total_bits(p, (prof_ev)ev);
        fprintf(fp, "%s,%" PRIu64 ",%" PRIu64 ",%.3f\n", EV_NAMES[ev],
                prof_total_count(p, (prof_ev)ev), bits, bits_to_bytes(bits));
    }
    if (fclose(fp) != 0) {
        return RANC_ERR_IO;
    }
    return RANC_OK;
}
