#ifndef RANC_CONFIG_H
#define RANC_CONFIG_H

#include <stdint.h>
#include <stdio.h>

/* Chien luoc quet dong CSRAM trong moi tick. */
typedef enum {
    RANC_ROW_SCAN_ALL = 0,  /* "all": moi dong 0..N-1 (giong ban goc) */
    RANC_ROW_SCAN_USED      /* "used": chi cac dong co neuron trong model */
} ranc_row_scan;

/* Chien luoc quet axon khi tinh mot neuron. */
typedef enum {
    RANC_AXON_SCAN_ALL = 0, /* "all": AND ca A axon (giong ban goc) */
    RANC_AXON_SCAN_ACTIVE   /* "active": chi cac axon co spike; tile khong co
                             * spike nao thi khong doc, khong tinh */
} ranc_axon_scan;

/* Chien luoc ghi lai dong CSRAM sau khi tinh. */
typedef enum {
    RANC_WRITEBACK_FULL_ROW = 0, /* "full_row": ghi ca dong (giong ban goc) */
    RANC_WRITEBACK_POTENTIAL     /* "potential": chi ghi truong v (bits bit) */
} ranc_writeback;

/* Tham so kien truc + tuy chon mo phong.
 * Ten truong = ten khoa trong JSON (configs/default.json). */
typedef struct {
    /* --- cac khoa cua simulator/config.json goc --- */
    uint32_t num_neurons;                     /* N */
    uint32_t num_axons;                       /* A */
    uint32_t num_cores_x;                     /* so core theo truc x (nx) */
    uint32_t num_cores_y;                     /* so core theo truc y (ny) */
    uint32_t num_weights;                     /* W */
    uint32_t max_tick_offset;                 /* T: so word cua scheduler */
    uint32_t neuron_block_trace_verbosity;
    uint32_t core_controller_trace_verbosity;
    uint32_t scheduler_trace_verbosity;
    uint32_t neuron_reset_type;               /* 0: V < th_neg, 1: V <= th_neg */
    /* --- khoa moi --- */
    uint32_t bits;                            /* do rong cac truong so */
    uint32_t sram_capacity_bytes;             /* dung luong CSRAM moi core */
    ranc_row_scan row_scan;
    ranc_axon_scan axon_scan;
    ranc_writeback writeback;
    uint32_t skip_idle_cores;                 /* 1 = bo qua core khong co spike */
    /* --- tinh theo tile (tile_engine.h) --- */
    uint32_t num_compute_units;               /* P: so neuron tinh song song / core */
    uint32_t tile_neurons;                    /* so dong (neuron) moi tile */
    uint32_t tile_axons;                      /* so cot (axon) moi tile, 0 = A */
} ranc_config;

/* Gia tri mac dinh (trung voi configs/default.json). */
void ranc_config_default(ranc_config *cfg);

/* Doc file JSON, ghi de cac khoa co trong file. Loi -> cfg giu nguyen. */
int ranc_config_load_json(ranc_config *cfg, const char *path);

/* Gan mot khoa theo ten, vd ("bits", "9"), ("row_scan", "all").
 * Loi -> cfg giu nguyen. */
int ranc_config_set(ranc_config *cfg, const char *key, const char *value);

/* Phan tich "key=value" (tu tuy chon --set). */
int ranc_config_set_kv(ranc_config *cfg, const char *kv);

/* Kiem tra cac rang buoc co ban. */
int ranc_config_validate(const ranc_config *cfg);

/* In cau hinh dang "key = value", moi dong mot khoa. */
void ranc_config_print(const ranc_config *cfg, FILE *fp);

const char *ranc_row_scan_name(ranc_row_scan v);
const char *ranc_axon_scan_name(ranc_axon_scan v);
const char *ranc_writeback_name(ranc_writeback v);

/* ceil(log2(x)); x <= 1 -> 0. */
uint32_t ranc_ceil_log2(uint32_t x);

/* So bit moi dong CSRAM:
 * A + bits*(5+W) + 1 + 2*bits + log2(A) + log2(T). Mac dinh = 368. */
uint32_t csram_row_bits(const ranc_config *cfg);

/* So axon thuc te cua mot tile: tile_axons, hoac A neu bang 0 / lon hon A. */
uint32_t ranc_config_tile_axons(const ranc_config *cfg);

/* So dong CSRAM vua dung luong: floor(sram_capacity_bytes * 8 / row_bits). */
uint32_t ranc_config_sram_rows(const ranc_config *cfg);

/* 1 neu SRAM chua du num_neurons dong, 0 neu khong.
 * validate() KHONG coi day la loi (de quet dung luong nho bang --set);
 * loi that chi bao khi model dung nhieu neuron hon so dong (model_json_load). */
int ranc_config_sram_fits(const ranc_config *cfg);

#endif
