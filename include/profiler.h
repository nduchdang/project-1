#ifndef RANC_PROFILER_H
#define RANC_PROFILER_H

#include <stdint.h>
#include <stdio.h>

/* 10 loai su kien phan cung duoc dem. */
typedef enum {
    PROF_SRAM_READ = 0,
    PROF_SRAM_WRITE,
    PROF_SCHED_READ,
    PROF_SCHED_WRITE,
    PROF_SCHED_CLEAR,
    PROF_OP_AND,
    PROF_OP_ADD,
    PROF_PKT_SEND,
    PROF_PKT_HOP,
    PROF_PKT_DELIVER,
    PROF_NUM_EVENTS
} prof_ev;

/* Bo dem theo (core, su kien): so lan (count) va tong so bit (bits).
 * Dem bang BIT; chi doi sang byte (bits_to_bytes) khi xuat CSV.
 * Moi ham prof_* nhan p == NULL thi khong lam gi va tra RANC_OK.
 * Goi loi (core/su kien ngoai mien) tra ma am va KHONG dem. */
typedef struct {
    uint32_t num_cores;
    uint64_t tick;      /* tick hien tai, ghi vao events.csv */
    uint64_t *count;    /* [num_cores * PROF_NUM_EVENTS] */
    uint64_t *bits;     /* [num_cores * PROF_NUM_EVENTS] */
    FILE *events_fp;    /* NULL = khong ghi events.csv */
} profiler_t;

const char *prof_ev_name(prof_ev ev);

/* So byte tuong ung (co the le: 368 bit = 46.0, 9 bit = 1.125). */
double bits_to_bytes(uint64_t bits);

int  prof_init(profiler_t *p, uint32_t num_cores);
void prof_free(profiler_t *p);

/* Mo events.csv: moi lan dem ghi mot dong tick,core,event,count,bits,bytes. */
int prof_open_events(profiler_t *p, const char *path);
void prof_set_tick(profiler_t *p, uint64_t tick);

/* Mot su kien dung 'bits' bit. */
int prof_event(profiler_t *p, uint32_t core, prof_ev ev, uint64_t bits);

/* 'n_ops' phep toan, moi phep rong 'width_bits' bit (OP_AND, OP_ADD). */
int prof_ops(profiler_t *p, uint32_t core, prof_ev ev, uint64_t n_ops,
             uint32_t width_bits);

uint64_t prof_count(const profiler_t *p, uint32_t core, prof_ev ev);
uint64_t prof_bits(const profiler_t *p, uint32_t core, prof_ev ev);
uint64_t prof_total_count(const profiler_t *p, prof_ev ev);
uint64_t prof_total_bits(const profiler_t *p, prof_ev ev);

/* Ghi summary.csv: event,count,bits,bytes (tong tren moi core). */
int prof_write_summary(const profiler_t *p, const char *path);

#endif
