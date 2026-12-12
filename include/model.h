#ifndef RANC_MODEL_H
#define RANC_MODEL_H

#include "grid.h"
#include "ranc_config.h"

/* Nap mo hinh mang (JSON) vao CSRAM cua cac core. Chua cai dat. */
int model_json_load(ranc_grid *g, const ranc_config *cfg, const char *path);

#endif
