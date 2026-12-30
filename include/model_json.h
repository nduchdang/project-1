#ifndef RANC_MODEL_JSON_H
#define RANC_MODEL_JSON_H

#include <stdint.h>

#include "grid.h"
#include "ranc_config.h"

/* ---- Model: input.json cua RANC goc ----
 * {
 *   "packets":    [ [ {destination_core:[x,y], destination_axon, destination_tick}, ... ],  <- tick 0
 *                   [ ... ], ... ],                                                         <- tick 1, ...
 *   "output_bus": { coordinates:[x,y], num_outputs },
 *   "cores": [ { coordinates:[x,y],
 *                connections: [neuron][axon] (0/1),
 *                axons: [loai axon 0..W-1],
 *                neurons: [ { current_potential, reset_potential, weights:[W], leak,
 *                             positive_threshold, negative_threshold, reset_mode,
 *                             destination_core_offset:[dx,dy], destination_axon,
 *                             destination_tick }, ... ] }, ... ]
 * }
 * Packet dau vao dung toa do tuyet doi (tinh tu (0,0)); neuron dung offset. */

/* Mot packet dau vao, bom vao luoi o tick cua no. */
typedef struct {
    uint32_t x, y;   /* destination_core (tuyet doi) */
    uint32_t axon;   /* destination_axon */
    uint32_t tick;   /* destination_tick (do tre d) */
} ranc_in_packet;

typedef struct {
    ranc_in_packet *items;
    uint32_t len;
    uint32_t cap;
} ranc_packet_list;

typedef struct {
    int has_output_bus;
    uint32_t out_x, out_y;     /* o output bus */
    uint32_t num_outputs;
    uint32_t num_cores;        /* so core co trong JSON */
    ranc_packet_list *ticks;   /* ticks[k] = packet bom o tick k */
    uint32_t num_ticks;
    char error[256];           /* mo ta loi gan nhat (chi de in) */
} ranc_model;

void model_init(ranc_model *m);
void model_free(ranc_model *m);
uint64_t model_num_packets(const ranc_model *m);

/* Bo moi packet dau vao, giu nguyen phan con lai. */
void model_clear_packets(ranc_model *m);

/* Them packet vao tick 'tick' (mo rong mang neu can). Loi -> m giu nguyen. */
int model_add_packet(ranc_model *m, uint32_t tick, const ranc_in_packet *p);

/* Nap input.json vao luoi g va model m.
 * - Kiem tra kich thuoc, pham vi bit, toa do, dung luong SRAM.
 * - Mang ngan hon thi phan thieu = 0; dong khong dung = dong mac dinh.
 * - Ghi CSRAM bang core_sram_row_mut: KHONG dem.
 * - Loi -> tra ma am, g va m (tru m->error) giu nguyen.
 *   RANC_ERR_CAPACITY: core dung nhieu neuron hon so dong SRAM. */
int model_json_load(ranc_model *m, ranc_grid *g, const ranc_config *cfg,
                    const char *path);

/* ---- model_meta.json ----
 * { "input_slices": [[start, end], ...],   lat cat [start, end) cua anh dau vao,
 *                                          lat j -> core (j, 0)
 *   "num_classes": 10, "pooling_step": 10 } lop c = tong cong c, c+step, ... */
#define RANC_MAX_SLICES 64u

typedef struct {
    uint32_t num_slices;
    uint32_t slice_start[RANC_MAX_SLICES];
    uint32_t slice_end[RANC_MAX_SLICES];
    uint32_t num_classes;
    uint32_t pooling_step;
} ranc_model_meta;

/* Loi -> meta giu nguyen. */
int model_meta_load(ranc_model_meta *meta, const char *path);

#endif
