#ifndef RANC_PREDICT_H
#define RANC_PREDICT_H

#include <stdint.h>
#include <stdio.h>

#include "model_json.h"
#include "output_bus.h"
#include "output_collector.h"

/* Du doan lop cho tung anh khi chay --mnist (T27).
 * Dung OutputCollector + AdditivePooling cua A (chi goi, khong sua):
 *   anh k duoc bom o tick k; voi mang 'latency' lop (config 1: 2 lop) cac
 *   spike cua anh k ra output bus trong tick k + latency.
 *   predict_hook gom spike cua tick do -> diem 10 lop -> lop du doan.
 * Moi anh ghi 1 dong vao predictions.csv:
 *   image,label,prediction,correct,score_0,...,score_{C-1}
 * (label = -1 neu khong co file nhan). */
#define PREDICT_MAX_CLASSES 64u

typedef struct {
    output_collector col;
    ranc_model_meta meta;
    uint32_t first;           /* chi so anh dau tien trong file MNIST */
    uint32_t count;           /* so anh */
    uint32_t latency;         /* so tick tu luc bom den luc ra output bus */
    const uint8_t *labels;    /* [count] hoac NULL */
    FILE *csv;                /* co the NULL */
    int verbose;              /* in tung anh ra stdout */
    uint32_t done;            /* so anh da du doan */
    uint32_t correct;
    uint32_t confusion[PREDICT_MAX_CLASSES][PREDICT_MAX_CLASSES];
} predictor;

int  predictor_init(predictor *p, const ranc_model_meta *meta,
                    uint32_t num_outputs, uint32_t first, uint32_t count,
                    uint32_t latency, const uint8_t *labels, FILE *csv);
void predictor_free(predictor *p);

/* Dung lam sim_tick_hook (ctx = predictor *). */
int predict_hook(void *ctx, const output_bus *bus, uint64_t gen_tick);

/* Do chinh xac (0..1); 0 neu chua co anh nao hoac khong co nhan. */
double predictor_accuracy(const predictor *p);

#endif
