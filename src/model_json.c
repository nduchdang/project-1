#include "model_json.h"
#include "csram_row.h"
#include "json_util.h"
#include "ranc_status.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ======================= model: packet theo tick ======================= */

void model_init(ranc_model *m)
{
    if (m != NULL) {
        memset(m, 0, sizeof(*m));
    }
}

void model_free(ranc_model *m)
{
    uint32_t i;
    if (m == NULL) {
        return;
    }
    for (i = 0; i < m->num_ticks; i++) {
        free(m->ticks[i].items);
    }
    free(m->ticks);
    memset(m, 0, sizeof(*m));
}

void model_clear_packets(ranc_model *m)
{
    uint32_t i;
    for (i = 0; m != NULL && i < m->num_ticks; i++) {
        free(m->ticks[i].items);
    }
    if (m != NULL) {
        free(m->ticks);
        m->ticks = NULL;
        m->num_ticks = 0;
    }
}

uint64_t model_num_packets(const ranc_model *m)
{
    uint64_t n = 0;
    uint32_t i;
    for (i = 0; m != NULL && i < m->num_ticks; i++) {
        n += m->ticks[i].len;
    }
    return n;
}

int model_add_packet(ranc_model *m, uint32_t tick, const ranc_in_packet *p)
{
    ranc_packet_list *ticks;
    ranc_packet_list *list;
    if (m == NULL || p == NULL || tick == UINT32_MAX) {
        return RANC_ERR_ARG;
    }
    ticks = m->ticks;
    if (tick >= m->num_ticks) {
        /* mang moi; chi thay mang cu khi moi thu da thanh cong */
        ticks = (ranc_packet_list *)calloc((size_t)tick + 1u, sizeof(*ticks));
        if (ticks == NULL) {
            return RANC_ERR_CAPACITY;
        }
        if (m->num_ticks > 0) {
            memcpy(ticks, m->ticks, (size_t)m->num_ticks * sizeof(*ticks));
        }
    }
    list = &ticks[tick];
    if (list->len == list->cap) {
        uint32_t new_cap = list->cap == 0 ? 16u : list->cap * 2u;
        ranc_in_packet *items = (ranc_in_packet *)realloc(
            list->items, (size_t)new_cap * sizeof(*items));
        if (items == NULL) {
            if (ticks != m->ticks) {
                free(ticks);
            }
            return RANC_ERR_CAPACITY;
        }
        list->items = items;
        list->cap = new_cap;
    }
    list->items[list->len++] = *p;
    if (ticks != m->ticks) {
        free(m->ticks);
        m->ticks = ticks;
        m->num_ticks = tick + 1u;
    }
    return RANC_OK;
}

/* ======================= nap input.json ======================= */

typedef struct {
    uint32_t x, y, n;                  /* toa do, so neuron */
    csram_row_t *rows;                 /* [n] */
    uint8_t axon_type[RANC_MAX_AXONS];
} tmp_core;

typedef struct {
    ranc_model *err;          /* noi ghi thong bao loi */
    const ranc_config *cfg;
    const ranc_grid *g;
    ranc_model nm;            /* model moi (chi gan vao m khi thanh cong) */
    tmp_core *tc;
    uint32_t ntc;
} load_ctx;

static int fail(ranc_model *m, int rc, const char *fmt, ...)
{
    va_list ap;
    if (m != NULL) {
        va_start(ap, fmt);
        vsnprintf(m->error, sizeof(m->error), fmt, ap);
        va_end(ap);
    }
    return rc;
}

static const cJSON *member(const cJSON *obj, const char *key)
{
    return cJSON_GetObjectItemCaseSensitive(obj, key);
}

static int get_int(load_ctx *c, const cJSON *obj, const char *key,
                   int64_t *out, const char *where)
{
    const cJSON *it = member(obj, key);
    if (it == NULL) {
        return fail(c->err, RANC_ERR_ARG, "%s: thieu khoa \"%s\"", where, key);
    }
    if (json_get_int(it, out) != RANC_OK) {
        return fail(c->err, RANC_ERR_ARG, "%s: \"%s\" phai la so nguyen",
                    where, key);
    }
    return RANC_OK;
}

static int get_array(load_ctx *c, const cJSON *obj, const char *key,
                     const cJSON **out, const char *where)
{
    const cJSON *it = member(obj, key);
    if (it == NULL) {
        return fail(c->err, RANC_ERR_ARG, "%s: thieu khoa \"%s\"", where, key);
    }
    if (!cJSON_IsArray(it)) {
        return fail(c->err, RANC_ERR_ARG, "%s: \"%s\" phai la mang", where, key);
    }
    *out = it;
    return RANC_OK;
}

/* Mang 2 so nguyen [a, b]. */
static int get_pair(load_ctx *c, const cJSON *obj, const char *key,
                    int64_t v[2], const char *where)
{
    const cJSON *arr;
    int rc = get_array(c, obj, key, &arr, where);
    if (rc != RANC_OK) {
        return rc;
    }
    if (cJSON_GetArraySize(arr) != 2 ||
        json_get_int(cJSON_GetArrayItem(arr, 0), &v[0]) != RANC_OK ||
        json_get_int(cJSON_GetArrayItem(arr, 1), &v[1]) != RANC_OK) {
        return fail(c->err, RANC_ERR_ARG, "%s: \"%s\" phai la [so, so]",
                    where, key);
    }
    return RANC_OK;
}

static int in_grid(const ranc_config *cfg, int64_t x, int64_t y)
{
    return x >= 0 && y >= 0 && x < (int64_t)cfg->num_cores_x &&
           y < (int64_t)cfg->num_cores_y;
}

static int parse_output_bus(load_ctx *c, const cJSON *root)
{
    const cJSON *ob = member(root, "output_bus");
    const char *where = "output_bus";
    uint32_t max_out = (uint32_t)1u << ranc_ceil_log2(c->cfg->num_axons);
    int64_t xy[2], n;
    int rc;
    if (ob == NULL || !cJSON_IsObject(ob)) {
        return fail(c->err, RANC_ERR_ARG, "thieu doi tuong \"output_bus\"");
    }
    if ((rc = get_pair(c, ob, "coordinates", xy, where)) != RANC_OK ||
        (rc = get_int(c, ob, "num_outputs", &n, where)) != RANC_OK) {
        return rc;
    }
    if (!in_grid(c->cfg, xy[0], xy[1])) {
        return fail(c->err, RANC_ERR_RANGE,
                    "output_bus: toa do (%lld,%lld) ngoai luoi %ux%u",
                    (long long)xy[0], (long long)xy[1],
                    c->cfg->num_cores_x, c->cfg->num_cores_y);
    }
    if (n < 1 || n > (int64_t)max_out) {
        return fail(c->err, RANC_ERR_RANGE,
                    "output_bus: num_outputs = %lld ngoai [1, %u]",
                    (long long)n, max_out);
    }
    c->nm.has_output_bus = 1;
    c->nm.out_x = (uint32_t)xy[0];
    c->nm.out_y = (uint32_t)xy[1];
    c->nm.num_outputs = (uint32_t)n;
    return RANC_OK;
}

/* Mot neuron -> csram_row_t. conn_row co the NULL (thieu -> 0). */
static int parse_neuron(load_ctx *c, const cJSON *nj, const cJSON *conn_row,
                        uint32_t x, uint32_t y, uint32_t idx, csram_row_t *r)
{
    const ranc_config *cfg = c->cfg;
    char where[64];
    const cJSON *w;
    int64_t v[8], off[2], tx, ty;
    static const char *const KEYS[8] = {
        "current_potential", "reset_potential", "leak", "positive_threshold",
        "negative_threshold", "reset_mode", "destination_axon",
        "destination_tick"
    };
    uint32_t i, limit;
    int rc, to_bus;

    snprintf(where, sizeof(where), "core (%u,%u) neuron %u", x, y, idx);
    if (!cJSON_IsObject(nj)) {
        return fail(c->err, RANC_ERR_ARG, "%s: phai la doi tuong", where);
    }
    for (i = 0; i < 8; i++) {
        if ((rc = get_int(c, nj, KEYS[i], &v[i], where)) != RANC_OK) {
            return rc;
        }
    }
    if ((rc = get_array(c, nj, "weights", &w, where)) != RANC_OK ||
        (rc = get_pair(c, nj, "destination_core_offset", off, where)) != RANC_OK) {
        return rc;
    }

    memset(r, 0, sizeof(*r));
    r->v = (int32_t)v[0];
    r->v_reset = (int32_t)v[1];
    r->leak = (int32_t)v[2];
    r->th_pos = (int32_t)v[3];
    r->th_neg = (int32_t)v[4];

    if ((uint32_t)cJSON_GetArraySize(w) > cfg->num_weights) {
        return fail(c->err, RANC_ERR_RANGE, "%s: %d trong so > num_weights = %u",
                    where, cJSON_GetArraySize(w), cfg->num_weights);
    }
    for (i = 0; i < (uint32_t)cJSON_GetArraySize(w); i++) {
        int64_t wv;
        if (json_get_int(cJSON_GetArrayItem(w, (int)i), &wv) != RANC_OK) {
            return fail(c->err, RANC_ERR_ARG, "%s: weights[%u] phai la so nguyen",
                        where, i);
        }
        r->weights[i] = (int32_t)wv;
    }

    if (v[5] != 0 && v[5] != 1) {
        return fail(c->err, RANC_ERR_RANGE, "%s: reset_mode phai la 0 hoac 1", where);
    }
    r->reset_mode = (uint32_t)v[5];

    tx = (int64_t)x + off[0];
    ty = (int64_t)y + off[1];
    if (!in_grid(cfg, tx, ty)) {
        return fail(c->err, RANC_ERR_RANGE,
                    "%s: dich (%lld,%lld) = (%u,%u) + (%lld,%lld) ngoai luoi",
                    where, (long long)tx, (long long)ty, x, y,
                    (long long)off[0], (long long)off[1]);
    }
    r->dx = (int32_t)off[0];
    r->dy = (int32_t)off[1];

    to_bus = c->nm.has_output_bus && tx == (int64_t)c->nm.out_x &&
             ty == (int64_t)c->nm.out_y;
    limit = to_bus ? c->nm.num_outputs : cfg->num_axons;
    if (v[6] < 0 || v[6] >= (int64_t)limit) {
        return fail(c->err, RANC_ERR_RANGE, "%s: destination_axon = %lld ngoai [0, %u)%s",
                    where, (long long)v[6], limit, to_bus ? " (output bus)" : "");
    }
    r->dst_axon = (uint32_t)v[6];
    if (v[7] < 0 || v[7] >= (int64_t)cfg->max_tick_offset) {
        return fail(c->err, RANC_ERR_RANGE, "%s: destination_tick = %lld ngoai [0, %u)",
                    where, (long long)v[7], cfg->max_tick_offset);
    }
    r->dst_tick = (uint32_t)v[7];

    if (conn_row != NULL) {
        for (i = 0; i < (uint32_t)cJSON_GetArraySize(conn_row); i++) {
            int64_t b = 0;
            json_get_int(cJSON_GetArrayItem(conn_row, (int)i), &b); /* da kiem tra */
            bitvec_set(r->conn, i, b == 1);
        }
    }

    if (csram_row_check(cfg, r) != RANC_OK) {
        return fail(c->err, RANC_ERR_RANGE,
                    "%s: gia tri vuot do rong %u bit (co dau: [%lld, %lld])",
                    where, cfg->bits, -(1LL << (cfg->bits - 1)),
                    (1LL << (cfg->bits - 1)) - 1);
    }
    return RANC_OK;
}

/* connections: <= N hang, moi hang <= A phan tu 0/1. */
static int check_connections(load_ctx *c, const cJSON *conn, const char *where)
{
    const ranc_config *cfg = c->cfg;
    int i, j, nrow = cJSON_GetArraySize(conn);
    if ((uint32_t)nrow > cfg->num_neurons) {
        return fail(c->err, RANC_ERR_RANGE, "%s: connections co %d hang > num_neurons = %u",
                    where, nrow, cfg->num_neurons);
    }
    for (i = 0; i < nrow; i++) {
        const cJSON *row = cJSON_GetArrayItem(conn, i);
        if (!cJSON_IsArray(row)) {
            return fail(c->err, RANC_ERR_ARG, "%s: connections[%d] phai la mang", where, i);
        }
        if ((uint32_t)cJSON_GetArraySize(row) > cfg->num_axons) {
            return fail(c->err, RANC_ERR_RANGE,
                        "%s: connections[%d] co %d phan tu > num_axons = %u",
                        where, i, cJSON_GetArraySize(row), cfg->num_axons);
        }
        for (j = 0; j < cJSON_GetArraySize(row); j++) {
            int64_t b;
            if (json_get_int(cJSON_GetArrayItem(row, j), &b) != RANC_OK ||
                (b != 0 && b != 1)) {
                return fail(c->err, RANC_ERR_RANGE,
                            "%s: connections[%d][%d] phai la 0 hoac 1", where, i, j);
            }
        }
    }
    return RANC_OK;
}

static int parse_core(load_ctx *c, const cJSON *cj, uint32_t k, tmp_core *t)
{
    const ranc_config *cfg = c->cfg;
    const cJSON *neurons, *conn, *axons;
    char where[48];
    int64_t xy[2];
    uint32_t i, rows;
    int rc;

    snprintf(where, sizeof(where), "cores[%u]", k);
    if (!cJSON_IsObject(cj)) {
        return fail(c->err, RANC_ERR_ARG, "%s: phai la doi tuong", where);
    }
    if ((rc = get_pair(c, cj, "coordinates", xy, where)) != RANC_OK) {
        return rc;
    }
    if (!in_grid(cfg, xy[0], xy[1])) {
        return fail(c->err, RANC_ERR_RANGE, "%s: toa do (%lld,%lld) ngoai luoi %ux%u",
                    where, (long long)xy[0], (long long)xy[1],
                    cfg->num_cores_x, cfg->num_cores_y);
    }
    t->x = (uint32_t)xy[0];
    t->y = (uint32_t)xy[1];
    snprintf(where, sizeof(where), "core (%u,%u)", t->x, t->y);
    if (c->nm.has_output_bus && t->x == c->nm.out_x && t->y == c->nm.out_y) {
        return fail(c->err, RANC_ERR_ARG, "%s: trung o output bus", where);
    }
    for (i = 0; i < c->ntc; i++) {
        if (c->tc[i].x == t->x && c->tc[i].y == t->y) {
            return fail(c->err, RANC_ERR_ARG, "%s: xuat hien hai lan", where);
        }
    }

    if ((rc = get_array(c, cj, "neurons", &neurons, where)) != RANC_OK ||
        (rc = get_array(c, cj, "connections", &conn, where)) != RANC_OK ||
        (rc = get_array(c, cj, "axons", &axons, where)) != RANC_OK) {
        return rc;
    }

    t->n = (uint32_t)cJSON_GetArraySize(neurons);
    if (t->n > cfg->num_neurons) {
        return fail(c->err, RANC_ERR_RANGE, "%s: %u neuron > num_neurons = %u",
                    where, t->n, cfg->num_neurons);
    }
    rows = c->g->cores[t->x + t->y * c->g->nx].sram.num_rows;
    if (t->n > rows) {
        return fail(c->err, RANC_ERR_CAPACITY,
                    "%s: dung %u neuron nhung SRAM %u byte chi chua %u dong",
                    where, t->n, cfg->sram_capacity_bytes, rows);
    }
    if ((rc = check_connections(c, conn, where)) != RANC_OK) {
        return rc;
    }

    if ((uint32_t)cJSON_GetArraySize(axons) > cfg->num_axons) {
        return fail(c->err, RANC_ERR_RANGE, "%s: axons co %d phan tu > num_axons = %u",
                    where, cJSON_GetArraySize(axons), cfg->num_axons);
    }
    memset(t->axon_type, 0, sizeof(t->axon_type));
    for (i = 0; i < (uint32_t)cJSON_GetArraySize(axons); i++) {
        int64_t ty;
        if (json_get_int(cJSON_GetArrayItem(axons, (int)i), &ty) != RANC_OK ||
            ty < 0 || ty >= (int64_t)cfg->num_weights) {
            return fail(c->err, RANC_ERR_RANGE, "%s: axons[%u] phai trong [0, %u)",
                        where, i, cfg->num_weights);
        }
        t->axon_type[i] = (uint8_t)ty;
    }

    if (t->n > 0) {
        t->rows = (csram_row_t *)calloc(t->n, sizeof(csram_row_t));
        if (t->rows == NULL) {
            return fail(c->err, RANC_ERR_CAPACITY, "%s: het bo nho", where);
        }
    }
    for (i = 0; i < t->n; i++) {
        const cJSON *row = (int)i < cJSON_GetArraySize(conn)
                               ? cJSON_GetArrayItem(conn, (int)i) : NULL;
        rc = parse_neuron(c, cJSON_GetArrayItem(neurons, (int)i), row,
                          t->x, t->y, i, &t->rows[i]);
        if (rc != RANC_OK) {
            return rc;
        }
    }
    return RANC_OK;
}

static int parse_cores(load_ctx *c, const cJSON *root)
{
    const cJSON *cores = member(root, "cores");
    uint32_t n, k;
    int rc;
    if (cores == NULL || !cJSON_IsArray(cores)) {
        return fail(c->err, RANC_ERR_ARG, "thieu mang \"cores\"");
    }
    n = (uint32_t)cJSON_GetArraySize(cores);
    if (n > c->cfg->num_cores_x * c->cfg->num_cores_y) {
        return fail(c->err, RANC_ERR_RANGE, "co %u core > %u o cua luoi", n,
                    c->cfg->num_cores_x * c->cfg->num_cores_y);
    }
    if (n == 0) {
        return RANC_OK;
    }
    c->tc = (tmp_core *)calloc(n, sizeof(tmp_core));
    if (c->tc == NULL) {
        return fail(c->err, RANC_ERR_CAPACITY, "het bo nho");
    }
    for (k = 0; k < n; k++) {
        rc = parse_core(c, cJSON_GetArrayItem(cores, (int)k), k, &c->tc[k]);
        c->ntc = k + 1u; /* de giai phong ca core dang do */
        if (rc != RANC_OK) {
            return rc;
        }
    }
    return RANC_OK;
}

static int parse_packets(load_ctx *c, const cJSON *root)
{
    const ranc_config *cfg = c->cfg;
    const cJSON *packets = member(root, "packets");
    const cJSON *tick_arr, *pj;
    uint32_t tick = 0, idx;
    char where[64];
    int rc;
    if (packets == NULL || !cJSON_IsArray(packets)) {
        return fail(c->err, RANC_ERR_ARG, "thieu mang \"packets\"");
    }
    cJSON_ArrayForEach(tick_arr, packets) {
        if (!cJSON_IsArray(tick_arr)) {
            return fail(c->err, RANC_ERR_ARG, "packets[%u] phai la mang", tick);
        }
        idx = 0;
        cJSON_ArrayForEach(pj, tick_arr) {
            ranc_in_packet p;
            int64_t xy[2], axon, dt;
            snprintf(where, sizeof(where), "packets[%u][%u]", tick, idx);
            if (!cJSON_IsObject(pj)) {
                return fail(c->err, RANC_ERR_ARG, "%s: phai la doi tuong", where);
            }
            if ((rc = get_pair(c, pj, "destination_core", xy, where)) != RANC_OK ||
                (rc = get_int(c, pj, "destination_axon", &axon, where)) != RANC_OK ||
                (rc = get_int(c, pj, "destination_tick", &dt, where)) != RANC_OK) {
                return rc;
            }
            if (!in_grid(cfg, xy[0], xy[1])) {
                return fail(c->err, RANC_ERR_RANGE, "%s: core (%lld,%lld) ngoai luoi",
                            where, (long long)xy[0], (long long)xy[1]);
            }
            if (axon < 0 || axon >= (int64_t)cfg->num_axons) {
                return fail(c->err, RANC_ERR_RANGE, "%s: destination_axon = %lld ngoai [0, %u)",
                            where, (long long)axon, cfg->num_axons);
            }
            if (dt < 0 || dt >= (int64_t)cfg->max_tick_offset) {
                return fail(c->err, RANC_ERR_RANGE, "%s: destination_tick = %lld ngoai [0, %u)",
                            where, (long long)dt, cfg->max_tick_offset);
            }
            p.x = (uint32_t)xy[0];
            p.y = (uint32_t)xy[1];
            p.axon = (uint32_t)axon;
            p.tick = (uint32_t)dt;
            if (model_add_packet(&c->nm, tick, &p) != RANC_OK) {
                return fail(c->err, RANC_ERR_CAPACITY, "%s: het bo nho", where);
            }
            idx++;
        }
        tick++;
    }
    /* giu dung so tick ke ca khi cac tick cuoi rong */
    if (tick > c->nm.num_ticks) {
        ranc_packet_list *t = (ranc_packet_list *)realloc(
            c->nm.ticks, (size_t)tick * sizeof(*t));
        if (t == NULL) {
            return fail(c->err, RANC_ERR_CAPACITY, "het bo nho");
        }
        memset(t + c->nm.num_ticks, 0,
               (size_t)(tick - c->nm.num_ticks) * sizeof(*t));
        c->nm.ticks = t;
        c->nm.num_ticks = tick;
    }
    return RANC_OK;
}

/* Moi thu da hop le: ghi vao luoi (khong dem) va thay model. */
static void commit(load_ctx *c, ranc_model *m, ranc_grid *g)
{
    uint32_t i, k;
    for (i = 0; i < g->nx * g->ny; i++) {
        core_reset(&g->cores[i], c->cfg);
    }
    for (k = 0; k < c->ntc; k++) {
        tmp_core *t = &c->tc[k];
        ranc_core *core = &g->cores[t->x + t->y * g->nx];
        for (i = 0; i < t->n; i++) {
            csram_row_encode(c->cfg, &t->rows[i],
                             core_sram_row_mut(&core->sram, i));
        }
        memcpy(core->axon_type, t->axon_type, core->num_axons);
        core->num_neurons_used = t->n;
    }
    if (c->nm.has_output_bus) {
        ranc_core *ob = &g->cores[c->nm.out_x + c->nm.out_y * g->nx];
        ob->is_output_bus = 1;
        ob->num_outputs = c->nm.num_outputs;
    }
    c->nm.num_cores = c->ntc;
    model_free(m);
    *m = c->nm;
    model_init(&c->nm);
}

int model_json_load(ranc_model *m, ranc_grid *g, const ranc_config *cfg,
                    const char *path)
{
    load_ctx c;
    cJSON *root;
    uint32_t k;
    int rc;

    if (m == NULL) {
        return RANC_ERR_ARG;
    }
    if (g == NULL || cfg == NULL || path == NULL) {
        return fail(m, RANC_ERR_ARG, "tham so NULL");
    }
    if (g->cores == NULL || g->nx != cfg->num_cores_x ||
        g->ny != cfg->num_cores_y || g->cores[0].num_axons != cfg->num_axons ||
        g->cores[0].sram.row_bits != csram_row_bits(cfg) ||
        cfg->num_axons > RANC_MAX_AXONS) {
        return fail(m, RANC_ERR_ARG, "luoi khong khop voi cau hinh");
    }
    root = json_load_file(path, &rc);
    if (root == NULL) {
        return fail(m, rc, rc == RANC_ERR_IO ? "khong doc duoc file '%s'"
                                             : "'%s' khong phai JSON hop le", path);
    }

    memset(&c, 0, sizeof(c));
    c.err = m;
    c.cfg = cfg;
    c.g = g;
    model_init(&c.nm);

    if (!cJSON_IsObject(root)) {
        rc = fail(m, RANC_ERR_ARG, "'%s': goc phai la doi tuong JSON", path);
    } else if ((rc = parse_output_bus(&c, root)) == RANC_OK &&
               (rc = parse_cores(&c, root)) == RANC_OK &&
               (rc = parse_packets(&c, root)) == RANC_OK) {
        commit(&c, m, g);
        m->error[0] = '\0';
    }

    for (k = 0; k < c.ntc; k++) {
        free(c.tc[k].rows);
    }
    free(c.tc);
    model_free(&c.nm);
    cJSON_Delete(root);
    return rc;
}

/* ======================= model_meta.json ======================= */

int model_meta_load(ranc_model_meta *meta, const char *path)
{
    ranc_model_meta t;
    cJSON *root;
    const cJSON *it;
    int rc = RANC_OK, seen = 0;

    if (meta == NULL || path == NULL) {
        return RANC_ERR_ARG;
    }
    root = json_load_file(path, &rc);
    if (root == NULL) {
        return rc;
    }
    memset(&t, 0, sizeof(t));
    if (!cJSON_IsObject(root)) {
        rc = RANC_ERR_ARG;
    }
    for (it = root->child; rc == RANC_OK && it != NULL; it = it->next) {
        int64_t v;
        if (strcmp(it->string, "input_slices") == 0) {
            const cJSON *s;
            if (!cJSON_IsArray(it) || cJSON_GetArraySize(it) == 0 ||
                (uint32_t)cJSON_GetArraySize(it) > RANC_MAX_SLICES) {
                rc = RANC_ERR_RANGE;
                break;
            }
            cJSON_ArrayForEach(s, it) {
                int64_t a, b;
                if (!cJSON_IsArray(s) || cJSON_GetArraySize(s) != 2 ||
                    json_get_int(cJSON_GetArrayItem(s, 0), &a) != RANC_OK ||
                    json_get_int(cJSON_GetArrayItem(s, 1), &b) != RANC_OK) {
                    rc = RANC_ERR_ARG;
                    break;
                }
                if (a < 0 || b <= a) {
                    rc = RANC_ERR_RANGE;
                    break;
                }
                t.slice_start[t.num_slices] = (uint32_t)a;
                t.slice_end[t.num_slices] = (uint32_t)b;
                t.num_slices++;
            }
            seen |= 1;
        } else if (strcmp(it->string, "num_classes") == 0 ||
                   strcmp(it->string, "pooling_step") == 0) {
            if (json_get_int(it, &v) != RANC_OK) {
                rc = RANC_ERR_ARG;
            } else if (v < 1) {
                rc = RANC_ERR_RANGE;
            } else if (it->string[0] == 'n') {
                t.num_classes = (uint32_t)v;
                seen |= 2;
            } else {
                t.pooling_step = (uint32_t)v;
                seen |= 4;
            }
        } else {
            rc = RANC_ERR_ARG; /* khoa la */
        }
    }
    if (rc == RANC_OK && seen != 7) {
        rc = RANC_ERR_ARG; /* thieu khoa bat buoc */
    }
    cJSON_Delete(root);
    if (rc == RANC_OK) {
        *meta = t;
    }
    return rc;
}
