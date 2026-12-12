#ifndef RANC_NOC_H
#define RANC_NOC_H

#include <stdint.h>

#include "grid.h"

/* Goi spike di tren mang luoi: dich chuyen tuong doi (dx, dy),
 * axon dich va do tre d (ghi vao scheduler cua core dich). */
typedef struct {
    int32_t dx;
    int32_t dy;
    uint32_t axon;
    uint32_t delay;
} ranc_packet;

/* Gui goi tin tu core src_id. Chua cai dat. */
int noc_send(ranc_grid *g, uint32_t src_id, const ranc_packet *pkt);

#endif
