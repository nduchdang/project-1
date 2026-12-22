#ifndef RANC_NEURON_BLOCK_H
#define RANC_NEURON_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "csram_row.h"
#include "profiler.h"
#include "ranc_config.h"

/* HOP DONG GIUA B (core controller) VA A (neuron block).
 *
 * 1. Pham vi
 *    Moi lan goi tinh 1 neuron trong 1 tick. 'row' da duoc B giai ma
 *    (core_sram_read + csram_row_decode). A sua thang row->v; cac truong
 *    khac cua row khong doi. Ham luon ghi *fired: true neu neuron ban,
 *    false neu khong.
 *
 * 2. Thu tu tinh (dung theo RANC goc: neuronblock.cpp, corecontroller.cpp)
 *    a) AND: axon i (0..A-1) tich cuc khi bit i cua row->conn VA bit i cua
 *       axon_spikes deu bang 1.
 *    b) Cong weight theo loai axon: voi moi axon tich cuc,
 *       v += row->weights[axon_type[i]].
 *    c) Leak: v += row->leak (luon cong, ke ca khi khong co spike).
 *    d) So nguong duong: v >= th_pos -> *fired = true.
 *    e) Reset theo reset_mode (0 = tuyet doi, 1 = tuyen tinh):
 *       - v >= th_pos:      mode 0: v = v_reset;    mode 1: v = v - th_pos.
 *       - phia am: v < th_neg (cfg->neuron_reset_type = 0, bat doi xung)
 *                  hoac v <= th_neg (neuron_reset_type = 1, doi xung):
 *                           mode 0: v = -v_reset;   mode 1: v = v - th_neg.
 *       - con lai: giu nguyen v.
 *
 * 3. Phan cong dem
 *    - A dem qua prof (core = core_id):
 *        OP_AND: axon_scan = all:    1 phep, rong A bit.
 *                axon_scan = active: 1 phep, rong = so axon co spike;
 *                                    khong axon nao co spike thi khong dem.
 *        OP_ADD: (so axon tich cuc + 1 leak) phep, moi phep rong cfg->bits bit.
 *      So nguong va reset khong dem.
 *    - B dem SRAM_READ/WRITE, SCHED_*, PKT_* (cac ham core_sram_*, sched_*,
 *      noc_send tu dem).
 *    - Ham KHONG doc/ghi SRAM, KHONG tao packet. Neu *fired, B tao packet tu
 *      row->dx, dy, dst_axon, dst_tick.
 *    - prof == NULL thi khong dem.
 *
 * 4. Gia tri tra ve
 *    - RANC_OK.
 *    - RANC_ERR_ARG: cfg/row/axon_spikes/axon_type/fired NULL, hoac
 *      prof != NULL ma core_id >= prof->num_cores.
 *    - RANC_ERR_RANGE: axon tich cuc co axon_type >= W, hoac v cuoi cung
 *      khong vua cfg->bits bit co dau (bao loi, khong cat bot).
 *    Khi loi: row giu nguyen, khong dem gi, *fired khong xac dinh.
 *
 * Tham so
 *    axon_spikes: bitvec A bit (BITVEC_WORDS(A) word), lay tu
 *                 sched_read_current; B doc 1 lan moi tick, dung cho moi neuron.
 *    axon_type:   [A] loai cua tung axon, 0..W-1 (ranc_core.axon_type).
 *
 * axon_scan chi doi so dem, khong doi row->v va *fired.
 *
 * Core controller tinh theo tile (tile_engine.h) nen goi truc tiep hai buoc
 * neuron_block_accumulate + neuron_block_fire ben duoi. neuron_block_run ghep
 * dung hai buoc do cho ca A axon: mot neuron = mot tile 1 x A. */
int neuron_block_run(const ranc_config *cfg, csram_row_t *row,
                     const uint64_t *axon_spikes, const uint8_t *axon_type,
                     profiler_t *prof, uint32_t core_id, bool *fired);

/* Buoc 1 (cong weight): voi axon i trong [from, to) co conn[i] va
 * axon_spikes[i] deu bang 1: *v += row->weights[axon_type[i]], (*active)++.
 * conn: bitvec ket noi, chi doc cac bit trong [from, to). Khong dem.
 * RANC_ERR_RANGE: doan sai, hoac axon tich cuc co axon_type >= W. */
int neuron_block_accumulate(const ranc_config *cfg, const csram_row_t *row,
                            const uint64_t *conn, const uint64_t *axon_spikes,
                            const uint8_t *axon_type, uint32_t from,
                            uint32_t to, int64_t *v, uint64_t *active);

/* Buoc 2 (leak, nguong, reset; muc 2c-2e): v la tong sau buoc 1. Ghi row->v
 * va *fired. Khong dem. RANC_ERR_RANGE -> row giu nguyen. */
int neuron_block_fire(const ranc_config *cfg, csram_row_t *row, int64_t v,
                      bool *fired);

#endif
