/* Du doan lop tu output bus (T27): noi sim_run voi OutputCollector va
 * AdditivePooling cua A. */
#include "predict.h"

#include <string.h>

#include "additive_pooling.h"
#include "ranc_status.h"
#include "tensor.h"

int predictor_init(predictor *p, const ranc_model_meta *meta,
                   uint32_t num_outputs, uint32_t first, uint32_t count,
                   uint32_t latency, const uint8_t *labels, FILE *csv)
{
    uint32_t c;
    int rc;
    if (p == NULL || meta == NULL || num_outputs == 0) {
        return RANC_ERR_ARG;
    }
    if (meta->num_classes == 0 || meta->num_classes > PREDICT_MAX_CLASSES) {
        return RANC_ERR_RANGE;
    }
    memset(p, 0, sizeof(*p));
    rc = output_collector_init(&p->col, num_outputs);
    if (rc != RANC_OK) {
        return rc;
    }
    p->meta = *meta;
    p->first = first;
    p->count = count;
    p->latency = latency;
    p->labels = labels;
    p->csv = csv;
    if (csv != NULL) {
        fprintf(csv, "image,label,prediction,correct");
        for (c = 0; c < meta->num_classes; c++) {
            fprintf(csv, ",score_%u", (unsigned)c);
        }
        fputc('\n', csv);
    }
    return RANC_OK;
}

void predictor_free(predictor *p)
{
    if (p != NULL) {
        output_collector_free(&p->col);
    }
}

int predict_hook(void *ctx, const output_bus *bus, uint64_t gen_tick)
{
    predictor *p = (predictor *)ctx;
    float scores[PREDICT_MAX_CLASSES];
    Tensor *t = NULL;
    uint32_t img, pred = 0, c;
    int label = -1, rc;

    if (p == NULL || bus == NULL) {
        return RANC_ERR_ARG;
    }
    if (gen_tick < p->latency || gen_tick - p->latency >= p->count) {
        return RANC_OK; /* tick nay khong ung voi anh nao */
    }
    img = (uint32_t)(gen_tick - p->latency);

    rc = output_collector_reset(&p->col, p->first + img);
    if (rc == RANC_OK) {
        rc = output_collector_collect_tick(&p->col, bus, gen_tick);
    }
    if (rc == RANC_OK) {
        rc = output_collector_to_tensor(&p->col, &t);
    }
    if (rc == RANC_OK) {
        rc = additive_pooling_compute(t, &p->meta, scores);
    }
    tensor_free(t);
    if (rc == RANC_OK) {
        rc = additive_pooling_predict(scores, p->meta.num_classes, &pred);
    }
    if (rc != RANC_OK) {
        return rc;
    }

    if (p->labels != NULL) {
        label = p->labels[img];
        if (label == (int)pred) {
            p->correct++;
        }
        if ((uint32_t)label < PREDICT_MAX_CLASSES) {
            p->confusion[label][pred]++;
        }
    }
    p->done++;
    if (p->csv != NULL) {
        fprintf(p->csv, "%u,%d,%u,%d", (unsigned)(p->first + img), label,
                (unsigned)pred, label == (int)pred);
        for (c = 0; c < p->meta.num_classes; c++) {
            fprintf(p->csv, ",%g", (double)scores[c]);
        }
        fputc('\n', p->csv);
    }
    if (p->verbose) {
        printf("  anh %-6u nhan %-2d du doan %-2u diem:", (unsigned)(p->first + img),
               label, (unsigned)pred);
        for (c = 0; c < p->meta.num_classes; c++) {
            printf(" %g", (double)scores[c]);
        }
        printf("\n");
    }
    return RANC_OK;
}

double predictor_accuracy(const predictor *p)
{
    if (p == NULL || p->labels == NULL || p->done == 0) {
        return 0.0;
    }
    return (double)p->correct / (double)p->done;
}
