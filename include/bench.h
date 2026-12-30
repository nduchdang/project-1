#ifndef RANC_BENCH_H
#define RANC_BENCH_H

#include <stdint.h>
#include <stdio.h>

#include "profiler.h"
#include "ranc_config.h"

/* Gom su kien thanh 4 nhom de ve do thi (don vi: bit va so lan):
 *   load    = SRAM_READ + SCHED_READ           (doc bo nho)
 *   store   = SRAM_WRITE + SCHED_WRITE + SCHED_CLEAR (ghi bo nho)
 *   compute = OP_AND + OP_ADD                  (phep toan)
 *   comm    = PKT_SEND + PKT_HOP + PKT_DELIVER (truyen thong tren NoC) */
typedef enum {
    BENCH_LOAD = 0,
    BENCH_STORE,
    BENCH_COMPUTE,
    BENCH_COMM,
    BENCH_NUM_GROUPS
} bench_group;

const char *bench_group_name(bench_group g);
bench_group bench_group_of(prof_ev ev);

uint64_t bench_group_count(const profiler_t *p, bench_group g);
uint64_t bench_group_bits(const profiler_t *p, bench_group g);

/* Ghi dong tieu de cua benchmark.csv (khong xuong dong cuoi la '\n'). */
void bench_write_header(FILE *fp);

/* Ghi 1 dong: nhan (label), tham so cau hinh, so tick, so dong CSRAM/bit,
 * tong count + bits cua 10 su kien, 4 nhom load/store/compute/comm, roi
 * num_compute_units, kich thuoc tile, so lan goi va chu ky (tile_engine.h). */
void bench_write_row(FILE *fp, const char *label, const ranc_config *cfg,
                     uint64_t ticks, const profiler_t *p);

/* Them 1 dong vao file 'path'; file chua co hoac rong thi ghi tieu de truoc.
 * label khong duoc chua dau phay / xuong dong (RANC_ERR_ARG). */
int bench_append(const char *path, const char *label, const ranc_config *cfg,
                 uint64_t ticks, const profiler_t *p);

/* per_core.csv: core,x,y,event,count,bits,bytes (moi core x moi su kien). */
int bench_write_per_core(const char *path, const profiler_t *p, uint32_t nx);

/* calls.csv: core,x,y,call,count,cycles (call = load / compute / store). */
int bench_write_calls(const char *path, const profiler_t *p, uint32_t nx);

#endif
