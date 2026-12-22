#ifndef RANC_NOC_H
#define RANC_NOC_H

#include <stdint.h>

#include "grid.h"
#include "output_bus.h"
#include "ranc_config.h"

/* Goi spike di tren mang luoi: dich chuyen tuong doi (dx, dy),
 * axon dich va do tre d (ghi vao scheduler cua core dich). */
typedef struct {
    int32_t dx;
    int32_t dy;
    uint32_t axon;
    uint32_t delay;
} ranc_packet;

/* So bit cua 1 packet tren mang: dx, dy (moi truong cfg->bits bit)
 * + axon (log2 A) + delay (log2 T). Mac dinh 9 + 9 + 8 + 4 = 30. */
uint32_t noc_packet_bits(const ranc_config *cfg);

/* So hop (so lien ket di qua) = |dx| + |dy|. */
uint32_t noc_hops(const ranc_packet *pkt);

/* Gui packet tu o src_id, dinh tuyen XY giong router.cpp cua RANC goc:
 *   - di het theo X truoc (dx > 0: sang dong, x + 1; dx < 0: sang tay),
 *     roi theo Y (dy > 0: len bac, y + 1; dy < 0: xuong nam);
 *   - giao ngay trong tick (khong mo phong tre/tac nghen tren mang).
 * O dich = (x + dx, y + dy):
 *   - core thuong: sched_write(axon, delay) -> spike duoc xu ly o tick
 *     t + 1 + delay; delay = T-1 (roi vao word dang xu ly) hoac trung lap
 *     thi bi bo (scheduler tu xu ly, khong dem SCHED_WRITE);
 *   - output bus: output_bus_push(out, axon), axon < num_outputs.
 * Dem (moi su kien noc_packet_bits(cfg) bit):
 *   PKT_SEND    1 lan, tren o nguon;
 *   PKT_HOP     1 lan moi lien ket, tren o ma packet vua roi khoi;
 *   PKT_DELIVER 1 lan, tren o dich (ke ca khi scheduler bo packet).
 * Profiler lay tu core nguon (sram.prof), co the NULL.
 * Tra ve: >= 0 = ket qua sched_write (SCHED_WRITTEN / SCHED_DROP_*),
 *         hoac SCHED_WRITTEN khi giao cho output bus;
 *         < 0 = loi (dich ngoai luoi, axon ngoai mien, out NULL khi dich la
 *         output bus ...). Khi loi: khong dem gi, khong giao gi. */
int noc_send(ranc_grid *g, const ranc_config *cfg, uint32_t src_id,
             const ranc_packet *pkt, output_bus *out);

#endif
