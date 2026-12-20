/* Mang luoi (NoC) dinh tuyen XY (T22), theo router.cpp cua RANC goc.
 * Packet di theo X truoc roi theo Y; moi buoc la 1 hop. Giao ngay trong
 * tick: chi dem so hop, khong mo phong tre hay tac nghen. */
#include "noc.h"

#include "profiler.h"
#include "ranc_status.h"
#include "scheduler.h"

uint32_t noc_packet_bits(const ranc_config *cfg)
{
    if (cfg == NULL) {
        return 0;
    }
    return 2u * cfg->bits + ranc_ceil_log2(cfg->num_axons) +
           ranc_ceil_log2(cfg->max_tick_offset);
}

static uint32_t abs32(int32_t v)
{
    return v < 0 ? (uint32_t)(-(int64_t)v) : (uint32_t)v;
}

uint32_t noc_hops(const ranc_packet *pkt)
{
    return pkt == NULL ? 0u : abs32(pkt->dx) + abs32(pkt->dy);
}

int noc_send(ranc_grid *g, const ranc_config *cfg, uint32_t src_id,
             const ranc_packet *pkt, output_bus *out)
{
    const ranc_core *src;
    ranc_core *dst;
    profiler_t *prof;
    int64_t tx, ty;
    uint32_t x, y, bits;
    int32_t dx, dy;
    int rc;

    if (g == NULL || cfg == NULL || pkt == NULL || g->cores == NULL) {
        return RANC_ERR_ARG;
    }
    if (src_id >= grid_num_cores(g)) {
        return RANC_ERR_RANGE;
    }
    src = &g->cores[src_id];
    tx = (int64_t)src->x + pkt->dx;
    ty = (int64_t)src->y + pkt->dy;
    if (tx < 0 || ty < 0 || tx >= (int64_t)g->nx || ty >= (int64_t)g->ny) {
        return RANC_ERR_RANGE;
    }
    dst = grid_core(g, (uint32_t)tx, (uint32_t)ty);
    if (dst == NULL) {
        return RANC_ERR_RANGE;
    }

    /* Kiem tra truoc khi dem de loi thi khong dem gi. */
    if (dst->is_output_bus) {
        if (out == NULL) {
            return RANC_ERR_ARG;
        }
        if (pkt->axon >= dst->num_outputs) {
            return RANC_ERR_RANGE;
        }
    } else if (pkt->axon >= dst->sched.num_axons ||
               pkt->delay >= dst->sched.num_slots) {
        return RANC_ERR_RANGE;
    }

    prof = src->sram.prof;
    bits = noc_packet_bits(cfg);

    rc = prof_event(prof, src_id, PROF_PKT_SEND, bits);
    if (rc < 0) {
        return rc;
    }

    /* Di tung hop: X truoc, roi Y. Dem hop tren o vua roi khoi. */
    x = src->x;
    y = src->y;
    dx = pkt->dx;
    dy = pkt->dy;
    while (dx != 0 || dy != 0) {
        rc = prof_event(prof, x + y * g->nx, PROF_PKT_HOP, bits);
        if (rc < 0) {
            return rc;
        }
        if (dx > 0) {
            x++;
            dx--;
        } else if (dx < 0) {
            x--;
            dx++;
        } else if (dy > 0) {
            y++;
            dy--;
        } else {
            y--;
            dy++;
        }
    }

    rc = prof_event(prof, dst->id, PROF_PKT_DELIVER, bits);
    if (rc < 0) {
        return rc;
    }
    if (dst->is_output_bus) {
        rc = output_bus_push(out, pkt->axon);
        return rc < 0 ? rc : SCHED_WRITTEN;
    }
    return sched_write(&dst->sched, pkt->axon, pkt->delay);
}
