#include "json_util.h"
#include "ranc_status.h"

#include <stdio.h>
#include <stdlib.h>

static char *read_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    char *buf;
    long size;
    if (fp == NULL) {
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0 || (size = ftell(fp)) < 0 ||
        fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return NULL;
    }
    buf = (char *)malloc((size_t)size + 1u);
    if (buf == NULL) {
        fclose(fp);
        return NULL;
    }
    if (fread(buf, 1, (size_t)size, fp) != (size_t)size) {
        free(buf);
        fclose(fp);
        return NULL;
    }
    buf[size] = '\0';
    fclose(fp);
    return buf;
}

cJSON *json_load_file(const char *path, int *rc)
{
    char *text;
    cJSON *root;
    int dummy;
    if (rc == NULL) {
        rc = &dummy;
    }
    if (path == NULL) {
        *rc = RANC_ERR_ARG;
        return NULL;
    }
    text = read_file(path);
    if (text == NULL) {
        *rc = RANC_ERR_IO;
        return NULL;
    }
    root = cJSON_Parse(text);
    free(text);
    *rc = root == NULL ? RANC_ERR_ARG : RANC_OK;
    return root;
}

int json_get_int(const cJSON *item, int64_t *out)
{
    double d;
    if (item == NULL || out == NULL || !cJSON_IsNumber(item)) {
        return RANC_ERR_ARG;
    }
    d = item->valuedouble;
    if (d < -2147483648.0 || d > 2147483647.0 || d != (double)(int64_t)d) {
        return RANC_ERR_ARG;
    }
    *out = (int64_t)d;
    return RANC_OK;
}
