/* Cac ham chua cai dat. Moi ham chi tra RANC_ERR_NOT_IMPLEMENTED;
 * nguoi phu trach module thay the bang file .c rieng va xoa ham o day. */
#include "core_controller.h"
#include "neuron_block.h"
#include "noc.h"
#include "ranc_status.h"
#include "sim.h"

int neuron_block_run(const ranc_config *cfg, csram_row_t *row,
                     const uint64_t *axon_spikes, const uint8_t *axon_type,
                     profiler_t *prof, uint32_t core_id, bool *fired)
{
    (void)cfg;
    (void)row;
    (void)axon_spikes;
    (void)axon_type;
    (void)prof;
    (void)core_id;
    (void)fired;
    return RANC_ERR_NOT_IMPLEMENTED;
}

int core_controller_tick(ranc_grid *g, ranc_core *c, const ranc_config *cfg,
                         uint64_t tick, output_bus *out)
{
    (void)g;
    (void)c;
    (void)cfg;
    (void)tick;
    (void)out;
    return RANC_ERR_NOT_IMPLEMENTED;
}

int noc_send(ranc_grid *g, uint32_t src_id, const ranc_packet *pkt)
{
    (void)g;
    (void)src_id;
    (void)pkt;
    return RANC_ERR_NOT_IMPLEMENTED;
}

int sim_run(ranc_grid *g, const ranc_config *cfg, profiler_t *prof,
            uint64_t ticks, const char *out_dir)
{
    (void)g;
    (void)cfg;
    (void)prof;
    (void)ticks;
    (void)out_dir;
    return RANC_ERR_NOT_IMPLEMENTED;
}
