/* Cac ham chua cai dat. Moi ham chi tra RANC_ERR_NOT_IMPLEMENTED;
 * nguoi phu trach module thay the bang file .c rieng va xoa ham o day. */
#include "ranc_status.h"
#include "sim.h"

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
