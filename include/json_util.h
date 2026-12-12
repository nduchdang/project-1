#ifndef RANC_JSON_UTIL_H
#define RANC_JSON_UTIL_H

#include <stdint.h>

#include "cJSON.h"

/* Doc va phan tich file JSON. Tra NULL neu loi; *rc = RANC_ERR_IO (khong doc
 * duoc file) hoac RANC_ERR_ARG (JSON sai cu phap). Goi cJSON_Delete khi xong. */
cJSON *json_load_file(const char *path, int *rc);

/* Lay so nguyen tu item: phai la so, khong co phan le, nam trong int32.
 * RANC_OK, hoac RANC_ERR_ARG neu khong phai so nguyen. */
int json_get_int(const cJSON *item, int64_t *out);

#endif
