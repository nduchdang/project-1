#ifndef RANC_SIM_H
#define RANC_SIM_H

#include <stdint.h>
#include <stdio.h>

#include "grid.h"
#include "model_json.h"
#include "output_bus.h"
#include "profiler.h"
#include "ranc_config.h"

/* Vong lap mo phong chinh, theo rancgrid.cpp cua RANC goc:
 *   - truoc tick 1: bom packet cua tick 0 (model->ticks[0]);
 *   - moi tick t = 1..ticks:
 *       1) prof_set_tick(t);
 *       2) moi core: sched_advance (word ke tiep thanh word hien tai);
 *       3) output bus in dong cua tick truoc (t-1) roi xoa;
 *       4) bom packet cua tick t (model->ticks[t]);
 *       5) chay core_controller_tick cho moi core theo chi so tang dan.
 * Packet dau vao duoc bom qua router cua core (0,0) voi toa do tuyet doi
 * (offset = (x, y)), nen cung duoc dem PKT_SEND/HOP/DELIVER.
 *
 * Dong output: moi tick 1 dong, num_outputs gia tri 0/1, moi gia tri theo sau
 * mot dau cach (giong OutputBus::prepare cua RANC goc). Dong 1 luon rong
 * (chua co gi), dong t+1 = spike sinh ra trong tick t. Khong co output bus
 * thi moi dong rong. Spike lap lai o cung cong trong 1 tick chi tinh 1 lan.
 *
 * skip_idle_cores = 1: core co word scheduler hien tai bang 0 thi bo qua
 * (khong doc SRAM, khong tinh). Chi cho ket qua giong het khi neuron khong
 * tu ban khi khong co spike (leak = 0 ...); dung de do muc tiet kiem.
 *
 * out_fp: noi ghi dong output (NULL = khong ghi).
 * model: co the NULL (khong co packet dau vao). */
int sim_run_fp(ranc_grid *g, const ranc_config *cfg, profiler_t *prof,
               const ranc_model *model, uint64_t ticks, FILE *out_fp);

/* Ham goi lai moi tick, ngay truoc khi output bus in dong cua no:
 * bus chua cac spike sinh ra trong tick 'gen_tick' (1..ticks-1).
 * Tra RANC_OK de chay tiep, ma am de dung mo phong (ma do duoc tra ve). */
typedef int (*sim_tick_hook)(void *ctx, const output_bus *bus,
                             uint64_t gen_tick);

/* Nhu sim_run_fp, co them hook (co the NULL). */
int sim_run_hook(ranc_grid *g, const ranc_config *cfg, profiler_t *prof,
                 const ranc_model *model, uint64_t ticks, FILE *out_fp,
                 sim_tick_hook hook, void *ctx);

/* Nhu sim_run_fp, ghi ket qua vao thu muc out_dir (tao neu chua co):
 *   out_dir/output.txt   dong output moi tick (tao ca thu muc cha);
 *   out_dir/summary.csv  tong cac su kien (neu prof != NULL).
 * events.csv do nguoi goi mo bang prof_open_events (truoc khi goi ham nay)
 * vi file nay rat lon. */
int sim_run(ranc_grid *g, const ranc_config *cfg, profiler_t *prof,
            const ranc_model *model, uint64_t ticks, const char *out_dir);

/* Nhu sim_run, co them hook. */
int sim_run_dir_hook(ranc_grid *g, const ranc_config *cfg, profiler_t *prof,
                     const ranc_model *model, uint64_t ticks,
                     const char *out_dir, sim_tick_hook hook, void *ctx);

/* Tao thu muc, ke ca cac thu muc cha (nhu mkdir -p); da ton tai thi OK. */
int sim_make_dir(const char *path);

/* Ghep "dir/name" vao buf (cap byte). RANC_ERR_ARG neu khong vua. */
int sim_join_path(char *buf, size_t cap, const char *dir, const char *name);

#endif
