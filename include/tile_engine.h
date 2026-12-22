#ifndef RANC_TILE_ENGINE_H
#define RANC_TILE_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

#include "core.h"
#include "csram_row.h"
#include "ranc_config.h"

/* Tinh crossbar cua mot core theo tile, voi P compute unit (E1/E2, T34).
 *
 * Crossbar N x A duoc cat thanh cac tile Tn x Ta:
 *   Tn = tile_neurons (so dong), Ta = tile_axons (so cot, 0 = ca A).
 * Tn dong lien tiep la mot NHOM. Voi moi nhom, engine di lan luot cac tile
 * theo truc axon, giu tong do dang cua Tn neuron, roi cong leak / so nguong
 * va ghi lai mot lan. Mac dinh Tn = 1, Ta = A, P = 1: dung cach chay cua RANC
 * goc (tung neuron mot, doc ca dong 368 bit).
 *
 * Giao dich (so lan goi):
 *   load    : 1 moi tile. Doc doan conn cua tile o tung dong; tile dau tien
 *             cua nhom doc them phan tham so (V, nguong, weight, dich...).
 *   compute : 1 moi tile.
 *   store   : 1 moi nhom.
 * SRAM_READ / SRAM_WRITE dem tung dong: 1 load call = Tn lan SRAM_READ.
 *
 * axon_scan = active: tile ma doan spike toan 0 bi bo qua (khong doc, khong
 * tinh). Neu moi tile cua nhom deu bi bo qua thi con 1 load + 1 compute cho
 * phan tham so, vi leak va nguong van phai xet.
 * writeback = full_row: ghi lai dung cac bit da doc cua dong.
 *
 * Mo hinh chu ky (theo cong thuc 2.4 cua luan van RANC, 66050 chu ky / tick):
 *   load    : 1 chu ky moi dong doc (SRAM 1 cong);
 *   compute : ceil(so dong / P) x so axon xet (moi CU xet 1 axon / chu ky);
 *   store   : 1 chu ky moi dong ghi;
 *   them 2 chu ky moi tick (IDLE -> INIT va CLR SCHDLR).
 * Mac dinh: 2 + 256 x (1 + 256 + 1) = 66050. Cac buoc noi tiep nhau, khong
 * pipeline; khong tinh tre cua NoC. Day la mo hinh, khong phai do tren RTL.
 *
 * Ket qua (V, spike) khong phu thuoc Tn, Ta, P va axon_scan. */

#define TILE_OVERHEAD_CYCLES 2u

/* Mot neuron dang tinh trong nhom. */
typedef struct {
    uint64_t bits[BITVEC_WORDS(RANC_MAX_ROW_BITS)]; /* cac bit da doc */
    csram_row_t row;    /* da giai ma (conn chi gom cac tile da doc) */
    int64_t acc;        /* tong do dang */
    uint64_t active;    /* so phep cong weight */
    bool fired;
} tile_neuron;

typedef struct {
    tile_neuron *n;     /* [cap] */
    uint32_t cap;       /* = min(tile_neurons, so dong quet) */
    uint64_t loaded[BITVEC_WORDS(RANC_MAX_ROW_BITS)]; /* mask bit da doc */
} tile_group;

/* Cap phat vung dem cho nhom toi da 'rows' dong. */
int  tile_group_init(tile_group *g, uint32_t rows);
void tile_group_free(tile_group *g);

/* Load + compute cac dong [first, first + rows): dien g->n[0..rows-1].
 * SRAM chua doi. Dem SRAM_READ, OP_AND, OP_ADD, load/compute call, chu ky. */
int tile_group_compute(tile_group *g, ranc_core *c, const ranc_config *cfg,
                       const uint64_t *spikes, uint32_t first, uint32_t rows);

/* Ghi lai nhom theo cfg->writeback. Dem SRAM_WRITE, store call, chu ky. */
int tile_group_store(tile_group *g, ranc_core *c, const ranc_config *cfg,
                     uint32_t first, uint32_t rows);

#endif
