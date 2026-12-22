#include "ranc_config.h"
#include "csram_row.h"
#include "ranc_status.h"
#include "cJSON.h"
#include "json_util.h"

#include <errno.h>
#include <inttypes.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* ---- bang mo ta cac khoa ---- */

typedef enum { FIELD_U32, FIELD_ENUM } field_kind;

typedef struct {
    const char *name;
    size_t offset;
    field_kind kind;
    uint32_t max;               /* FIELD_U32: gia tri lon nhat (0 = khong gioi han) */
    const char *const *names;   /* FIELD_ENUM: ten tung gia tri */
    uint32_t num_names;
} field_desc;

static const char *const ROW_SCAN_NAMES[] = { "all", "used" };
static const char *const AXON_SCAN_NAMES[] = { "all", "active" };
static const char *const WRITEBACK_NAMES[] = { "full_row", "potential" };

#define NUM_OF(a) ((uint32_t)(sizeof(a) / sizeof((a)[0])))
#define U32(n, mx)   { #n, offsetof(ranc_config, n), FIELD_U32, (mx), NULL, 0 }
#define ENUMF(n, tb) { #n, offsetof(ranc_config, n), FIELD_ENUM, 0, (tb), NUM_OF(tb) }

static const field_desc FIELDS[] = {
    U32(num_neurons, 0),
    U32(num_axons, 0),
    U32(num_cores_x, 0),
    U32(num_cores_y, 0),
    U32(num_weights, 0),
    U32(max_tick_offset, 0),
    U32(neuron_block_trace_verbosity, 0),
    U32(core_controller_trace_verbosity, 0),
    U32(scheduler_trace_verbosity, 0),
    U32(neuron_reset_type, 1),
    U32(bits, 0),
    U32(sram_capacity_bytes, 0),
    ENUMF(row_scan, ROW_SCAN_NAMES),
    ENUMF(axon_scan, AXON_SCAN_NAMES),
    ENUMF(writeback, WRITEBACK_NAMES),
    U32(skip_idle_cores, 1),
    U32(num_compute_units, 0),
    U32(tile_neurons, 0),
    U32(tile_axons, 0),
};

#define NUM_FIELDS NUM_OF(FIELDS)

static const field_desc *find_field(const char *name)
{
    uint32_t i;
    if (name == NULL) {
        return NULL;
    }
    for (i = 0; i < NUM_FIELDS; i++) {
        if (strcmp(FIELDS[i].name, name) == 0) {
            return &FIELDS[i];
        }
    }
    return NULL;
}

static uint32_t *u32_ptr(ranc_config *cfg, const field_desc *f)
{
    return (uint32_t *)(void *)((char *)cfg + f->offset);
}

static uint32_t u32_load(const ranc_config *cfg, const field_desc *f)
{
    return *(const uint32_t *)(const void *)((const char *)cfg + f->offset);
}

/* Cac truong enum deu co kieu tuong thich int/unsigned (4 byte). */
static void enum_store(ranc_config *cfg, const field_desc *f, uint32_t v)
{
    unsigned int u = (unsigned int)v;
    memcpy((char *)cfg + f->offset, &u, sizeof(u));
}

static uint32_t enum_load(const ranc_config *cfg, const field_desc *f)
{
    unsigned int u;
    memcpy(&u, (const char *)cfg + f->offset, sizeof(u));
    return (uint32_t)u;
}

static const char *enum_name(const char *const *names, uint32_t n, uint32_t v)
{
    return v < n ? names[v] : "?";
}

const char *ranc_row_scan_name(ranc_row_scan v)
{
    return enum_name(ROW_SCAN_NAMES, NUM_OF(ROW_SCAN_NAMES), (uint32_t)v);
}

const char *ranc_axon_scan_name(ranc_axon_scan v)
{
    return enum_name(AXON_SCAN_NAMES, NUM_OF(AXON_SCAN_NAMES), (uint32_t)v);
}

const char *ranc_writeback_name(ranc_writeback v)
{
    return enum_name(WRITEBACK_NAMES, NUM_OF(WRITEBACK_NAMES), (uint32_t)v);
}

/* ---- gia tri mac dinh ---- */

void ranc_config_default(ranc_config *cfg)
{
    if (cfg == NULL) {
        return;
    }
    memset(cfg, 0, sizeof(*cfg));
    cfg->num_neurons = 256;
    cfg->num_axons = 256;
    cfg->num_cores_x = 4;
    cfg->num_cores_y = 3;
    cfg->num_weights = 4;
    cfg->max_tick_offset = 16;
    cfg->neuron_block_trace_verbosity = 0;
    cfg->core_controller_trace_verbosity = 0;
    cfg->scheduler_trace_verbosity = 0;
    cfg->neuron_reset_type = 1;
    cfg->bits = 9;
    cfg->sram_capacity_bytes = 11776; /* 256 dong x 46 byte */
    cfg->row_scan = RANC_ROW_SCAN_ALL;
    cfg->axon_scan = RANC_AXON_SCAN_ALL;
    cfg->writeback = RANC_WRITEBACK_FULL_ROW;
    cfg->skip_idle_cores = 0;
    cfg->num_compute_units = 1; /* RANC goc: 1 neuron block, tinh tung neuron */
    cfg->tile_neurons = 1;
    cfg->tile_axons = 0;
}

/* ---- phan tich gia tri ---- */

static int parse_u32(const char *s, uint32_t *out)
{
    char *end = NULL;
    unsigned long long v;
    if (s == NULL || *s == '\0' || *s == '-' || *s == '+' || *s == ' ') {
        return RANC_ERR_ARG;
    }
    errno = 0;
    v = strtoull(s, &end, 10);
    if (end == s || *end != '\0') {
        return RANC_ERR_ARG;
    }
    if (errno == ERANGE || v > 0xFFFFFFFFull) {
        return RANC_ERR_RANGE;
    }
    *out = (uint32_t)v;
    return RANC_OK;
}

static int find_enum(const field_desc *f, const char *s, uint32_t *out)
{
    uint32_t i;
    for (i = 0; i < f->num_names; i++) {
        if (strcmp(f->names[i], s) == 0) {
            *out = i;
            return RANC_OK;
        }
    }
    return RANC_ERR_ARG;
}

/* Gan gia tri da kiem tra; chi ghi vao cfg khi hop le. */
static int set_u32_checked(ranc_config *cfg, const field_desc *f, uint32_t v)
{
    if (f->max != 0 && v > f->max) {
        return RANC_ERR_RANGE;
    }
    *u32_ptr(cfg, f) = v;
    return RANC_OK;
}

int ranc_config_set(ranc_config *cfg, const char *key, const char *value)
{
    const field_desc *f;
    uint32_t v;
    int rc;
    if (cfg == NULL || key == NULL || value == NULL) {
        return RANC_ERR_ARG;
    }
    f = find_field(key);
    if (f == NULL) {
        return RANC_ERR_ARG;
    }
    if (f->kind == FIELD_ENUM) {
        rc = find_enum(f, value, &v);
        if (rc == RANC_OK) {
            enum_store(cfg, f, v);
        }
        return rc;
    }
    if (f->max == 1 && strcmp(value, "true") == 0) {
        v = 1;
    } else if (f->max == 1 && strcmp(value, "false") == 0) {
        v = 0;
    } else {
        rc = parse_u32(value, &v);
        if (rc != RANC_OK) {
            return rc;
        }
    }
    return set_u32_checked(cfg, f, v);
}

int ranc_config_set_kv(ranc_config *cfg, const char *kv)
{
    char key[64];
    const char *eq;
    size_t len;
    if (cfg == NULL || kv == NULL) {
        return RANC_ERR_ARG;
    }
    eq = strchr(kv, '=');
    if (eq == NULL) {
        return RANC_ERR_ARG;
    }
    len = (size_t)(eq - kv);
    if (len == 0 || len >= sizeof(key)) {
        return RANC_ERR_ARG;
    }
    memcpy(key, kv, len);
    key[len] = '\0';
    return ranc_config_set(cfg, key, eq + 1);
}

/* ---- JSON ---- */

static int apply_json_item(ranc_config *cfg, const cJSON *item)
{
    const field_desc *f = find_field(item->string);
    uint32_t v;
    if (f == NULL) {
        return RANC_ERR_ARG; /* khoa la */
    }
    if (f->kind == FIELD_ENUM) {
        if (!cJSON_IsString(item)) {
            return RANC_ERR_ARG;
        }
        if (find_enum(f, item->valuestring, &v) != RANC_OK) {
            return RANC_ERR_ARG;
        }
        enum_store(cfg, f, v);
        return RANC_OK;
    }
    if (f->max == 1 && cJSON_IsBool(item)) {
        *u32_ptr(cfg, f) = cJSON_IsTrue(item) ? 1u : 0u;
        return RANC_OK;
    }
    if (!cJSON_IsNumber(item)) {
        return RANC_ERR_ARG;
    }
    if (item->valuedouble < 0.0 || item->valuedouble > 4294967295.0) {
        return RANC_ERR_RANGE;
    }
    v = (uint32_t)item->valuedouble;
    if ((double)v != item->valuedouble) {
        return RANC_ERR_ARG; /* khong phai so nguyen */
    }
    return set_u32_checked(cfg, f, v);
}

int ranc_config_load_json(ranc_config *cfg, const char *path)
{
    ranc_config tmp;
    cJSON *root;
    const cJSON *item;
    int rc = RANC_OK;

    if (cfg == NULL || path == NULL) {
        return RANC_ERR_ARG;
    }
    root = json_load_file(path, &rc);
    if (root == NULL) {
        return rc;
    }
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return RANC_ERR_ARG;
    }
    tmp = *cfg; /* lam tren ban sao: loi giua chung khong lam hong cfg */
    cJSON_ArrayForEach(item, root) {
        rc = apply_json_item(&tmp, item);
        if (rc != RANC_OK) {
            break;
        }
    }
    cJSON_Delete(root);
    if (rc == RANC_OK) {
        *cfg = tmp;
    }
    return rc;
}

/* ---- kiem tra, in ---- */

int ranc_config_validate(const ranc_config *cfg)
{
    if (cfg == NULL) {
        return RANC_ERR_ARG;
    }
    if (cfg->num_neurons == 0 || cfg->num_axons == 0 ||
        cfg->num_weights == 0 || cfg->num_cores_x == 0 ||
        cfg->num_cores_y == 0 || cfg->sram_capacity_bytes == 0 ||
        cfg->num_compute_units == 0 || cfg->tile_neurons == 0) {
        return RANC_ERR_RANGE;
    }
    if (cfg->bits < 2 || cfg->bits > 32) {
        return RANC_ERR_RANGE;
    }
    if (cfg->max_tick_offset < 2) {
        return RANC_ERR_RANGE;
    }
    if (cfg->num_axons > RANC_MAX_AXONS || cfg->num_weights > RANC_MAX_WEIGHTS) {
        return RANC_ERR_RANGE;
    }
    if ((uint64_t)cfg->num_cores_x * cfg->num_cores_y > 0xFFFFFFFFull) {
        return RANC_ERR_RANGE;
    }
    if (cfg->neuron_reset_type > 1 || cfg->skip_idle_cores > 1 ||
        (uint32_t)cfg->row_scan >= NUM_OF(ROW_SCAN_NAMES) ||
        (uint32_t)cfg->axon_scan >= NUM_OF(AXON_SCAN_NAMES) ||
        (uint32_t)cfg->writeback >= NUM_OF(WRITEBACK_NAMES)) {
        return RANC_ERR_RANGE;
    }
    return RANC_OK;
}

void ranc_config_print(const ranc_config *cfg, FILE *fp)
{
    uint32_t i;
    if (cfg == NULL || fp == NULL) {
        return;
    }
    for (i = 0; i < NUM_FIELDS; i++) {
        const field_desc *f = &FIELDS[i];
        if (f->kind == FIELD_ENUM) {
            fprintf(fp, "  %-32s = %s\n", f->name,
                    enum_name(f->names, f->num_names, enum_load(cfg, f)));
        } else {
            fprintf(fp, "  %-32s = %" PRIu32 "\n", f->name,
                    u32_load(cfg, f));
        }
    }
}

uint32_t ranc_ceil_log2(uint32_t x)
{
    uint32_t n = 0;
    uint64_t v = 1;
    while (v < x) {
        v <<= 1;
        n++;
    }
    return n;
}

uint32_t ranc_config_tile_axons(const ranc_config *cfg)
{
    if (cfg->tile_axons == 0 || cfg->tile_axons > cfg->num_axons) {
        return cfg->num_axons;
    }
    return cfg->tile_axons;
}

uint32_t ranc_config_sram_rows(const ranc_config *cfg)
{
    uint32_t row_bits = csram_row_bits(cfg);
    if (row_bits == 0) {
        return 0;
    }
    return (uint32_t)(((uint64_t)cfg->sram_capacity_bytes * 8u) / row_bits);
}

int ranc_config_sram_fits(const ranc_config *cfg)
{
    return cfg != NULL && cfg->num_neurons <= ranc_config_sram_rows(cfg);
}

uint32_t csram_row_bits(const ranc_config *cfg)
{
    if (cfg == NULL) {
        return 0;
    }
    return cfg->num_axons
         + cfg->bits * (5u + cfg->num_weights)
         + 1u
         + 2u * cfg->bits
         + ranc_ceil_log2(cfg->num_axons)
         + ranc_ceil_log2(cfg->max_tick_offset);
}
