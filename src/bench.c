/* Xuat so lieu benchmark (T28/T30): 1 dong / 1 lan chay, de quet tham so
 * va ve do thi. */
#include "bench.h"

#include <inttypes.h>
#include <string.h>

#include "core_sram.h"
#include "noc.h"
#include "ranc_status.h"

static const char *const GROUP_NAMES[BENCH_NUM_GROUPS] = {
    "load", "store", "compute", "comm"
};

const char *bench_group_name(bench_group g)
{
    return (int)g >= 0 && g < BENCH_NUM_GROUPS ? GROUP_NAMES[g] : "unknown";
}

bench_group bench_group_of(prof_ev ev)
{
    switch (ev) {
    case PROF_SRAM_READ:
    case PROF_SCHED_READ:
        return BENCH_LOAD;
    case PROF_SRAM_WRITE:
    case PROF_SCHED_WRITE:
    case PROF_SCHED_CLEAR:
        return BENCH_STORE;
    case PROF_OP_AND:
    case PROF_OP_ADD:
        return BENCH_COMPUTE;
    default:
        return BENCH_COMM;
    }
}

uint64_t bench_group_count(const profiler_t *p, bench_group g)
{
    uint64_t s = 0;
    int ev;
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        if (bench_group_of((prof_ev)ev) == g) {
            s += prof_total_count(p, (prof_ev)ev);
        }
    }
    return s;
}

uint64_t bench_group_bits(const profiler_t *p, bench_group g)
{
    uint64_t s = 0;
    int ev;
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        if (bench_group_of((prof_ev)ev) == g) {
            s += prof_total_bits(p, (prof_ev)ev);
        }
    }
    return s;
}

void bench_write_header(FILE *fp)
{
    int ev, g;
    fprintf(fp, "label,num_neurons,num_axons,num_cores_x,num_cores_y,"
                "num_weights,max_tick_offset,bits,sram_capacity_bytes,"
                "row_scan,axon_scan,writeback,skip_idle_cores,ticks,"
                "row_bits,sram_rows,packet_bits");
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        fprintf(fp, ",%s_count,%s_bits", prof_ev_name((prof_ev)ev),
                prof_ev_name((prof_ev)ev));
    }
    for (g = 0; g < BENCH_NUM_GROUPS; g++) {
        fprintf(fp, ",%s_count,%s_bits", GROUP_NAMES[g], GROUP_NAMES[g]);
    }
    fprintf(fp, ",num_compute_units,tile_neurons,tile_axons,"
                "load_calls,compute_calls,store_calls,"
                "load_cycles,compute_cycles,store_cycles,cu_busy,sim_cycles");
    fputc('\n', fp);
}

void bench_write_row(FILE *fp, const char *label, const ranc_config *cfg,
                     uint64_t ticks, const profiler_t *p)
{
    int ev, g;
    fprintf(fp,
            "%s,%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32
            ",%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%s,%s,%s,%" PRIu32
            ",%" PRIu64 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32,
            label, cfg->num_neurons, cfg->num_axons, cfg->num_cores_x,
            cfg->num_cores_y, cfg->num_weights, cfg->max_tick_offset,
            cfg->bits, cfg->sram_capacity_bytes,
            ranc_row_scan_name(cfg->row_scan),
            ranc_axon_scan_name(cfg->axon_scan),
            ranc_writeback_name(cfg->writeback), cfg->skip_idle_cores, ticks,
            csram_row_bits(cfg), core_sram_max_rows(cfg),
            noc_packet_bits(cfg));
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        fprintf(fp, ",%" PRIu64 ",%" PRIu64, prof_total_count(p, (prof_ev)ev),
                prof_total_bits(p, (prof_ev)ev));
    }
    for (g = 0; g < BENCH_NUM_GROUPS; g++) {
        fprintf(fp, ",%" PRIu64 ",%" PRIu64,
                bench_group_count(p, (bench_group)g),
                bench_group_bits(p, (bench_group)g));
    }
    fprintf(fp, ",%" PRIu32 ",%" PRIu32 ",%" PRIu32, cfg->num_compute_units,
            cfg->tile_neurons, ranc_config_tile_axons(cfg));
    for (g = 0; g < PROF_NUM_CALLS; g++) {
        fprintf(fp, ",%" PRIu64, prof_total_calls(p, (prof_call_kind)g));
    }
    for (g = 0; g < PROF_NUM_CALLS; g++) {
        fprintf(fp, ",%" PRIu64, prof_total_cycles(p, (prof_call_kind)g));
    }
    fprintf(fp, ",%" PRIu64 ",%" PRIu64, prof_total_cu_busy(p),
            prof_sim_cycles(p));
    fputc('\n', fp);
}

int bench_append(const char *path, const char *label, const ranc_config *cfg,
                 uint64_t ticks, const profiler_t *p)
{
    FILE *fp;
    long size;
    if (path == NULL || label == NULL || cfg == NULL || p == NULL ||
        strpbrk(label, ",\r\n\"") != NULL) {
        return RANC_ERR_ARG;
    }
    fp = fopen(path, "ab");
    if (fp == NULL) {
        return RANC_ERR_IO;
    }
    fseek(fp, 0, SEEK_END);
    size = ftell(fp);
    if (size <= 0) {
        bench_write_header(fp);
    }
    bench_write_row(fp, label, cfg, ticks, p);
    if (fclose(fp) != 0) {
        return RANC_ERR_IO;
    }
    return RANC_OK;
}

int bench_write_calls(const char *path, const profiler_t *p, uint32_t nx)
{
    FILE *fp;
    uint32_t c;
    int k;
    if (path == NULL || p == NULL || nx == 0) {
        return RANC_ERR_ARG;
    }
    fp = fopen(path, "wb");
    if (fp == NULL) {
        return RANC_ERR_IO;
    }
    fprintf(fp, "core,x,y,call,count,cycles\n");
    for (c = 0; c < p->num_cores; c++) {
        for (k = 0; k < PROF_NUM_CALLS; k++) {
            fprintf(fp, "%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%s,%" PRIu64
                        ",%" PRIu64 "\n",
                    c, c % nx, c / nx, prof_call_name((prof_call_kind)k),
                    prof_calls(p, c, (prof_call_kind)k),
                    prof_cycles(p, c, (prof_call_kind)k));
        }
    }
    if (fclose(fp) != 0) {
        return RANC_ERR_IO;
    }
    return RANC_OK;
}

int bench_write_per_core(const char *path, const profiler_t *p, uint32_t nx)
{
    FILE *fp;
    uint32_t c;
    int ev;
    if (path == NULL || p == NULL || nx == 0) {
        return RANC_ERR_ARG;
    }
    fp = fopen(path, "wb");
    if (fp == NULL) {
        return RANC_ERR_IO;
    }
    fprintf(fp, "core,x,y,event,count,bits,bytes\n");
    for (c = 0; c < p->num_cores; c++) {
        for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
            uint64_t bits = prof_bits(p, c, (prof_ev)ev);
            fprintf(fp, "%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%s,%" PRIu64
                        ",%" PRIu64 ",%.3f\n",
                    c, c % nx, c / nx, prof_ev_name((prof_ev)ev),
                    prof_count(p, c, (prof_ev)ev), bits, bits_to_bytes(bits));
        }
    }
    if (fclose(fp) != 0) {
        return RANC_ERR_IO;
    }
    return RANC_OK;
}
