#include "core_sram.h"
#include "grid.h"
#include "model_json.h"
#include "profiler.h"
#include "ranc_config.h"
#include "ranc_status.h"
#include "sim.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_CONFIG "configs/default.json"
#define DEFAULT_OUT    "build/out"
#define DEFAULT_TICKS  16u
#define MAX_SETS       64

/* Ma thoat */
#define EXIT_ARGS      2  /* sai tham so dong lenh */
#define EXIT_NOT_IMPL  3  /* chay toi mot ham chua cai dat */

static void usage(const char *prog)
{
    fprintf(stderr,
            "Cach dung: %s [tuy chon]\n"
            "  --config <file>    file cau hinh JSON (mac dinh %s)\n"
            "  --set key=value    ghi de mot tham so (dung nhieu lan duoc)\n"
            "  --model <file>     mo hinh input.json can nap (tuy chon)\n"
            "  --ticks <n>        so tick can mo phong (mac dinh %u)\n"
            "  --out <thu muc>    thu muc ket qua (mac dinh %s):\n"
            "                     output.txt, summary.csv, events.csv\n"
            "  --no-events        khong ghi events.csv (file rat lon)\n"
            "  --help             in huong dan nay\n",
            prog, DEFAULT_CONFIG, DEFAULT_TICKS, DEFAULT_OUT);
}

static int need_value(int i, int argc, const char *opt)
{
    if (i + 1 >= argc) {
        fprintf(stderr, "loi: %s can mot gia tri\n", opt);
        return 0;
    }
    return 1;
}

/* In ket qua mot buoc. Tra 1 neu duoc di tiep (OK hoac chua cai dat). */
static int report(const char *step, int rc, int *not_impl)
{
    if (rc == RANC_OK) {
        printf("%s: ok\n", step);
        return 1;
    }
    if (rc == RANC_ERR_NOT_IMPLEMENTED) {
        printf("%s: %s\n", step, ranc_status_str(rc));
        *not_impl = 1;
        return 1;
    }
    fprintf(stderr, "loi: %s that bai: %s (ma %d)\n", step,
            ranc_status_str(rc), rc);
    return 0;
}

/* In tong cac su kien sau khi mo phong. */
static void print_totals(const profiler_t *prof, const char *out_dir)
{
    int ev;
    printf("tong ket (%s/summary.csv):\n", out_dir);
    for (ev = 0; ev < PROF_NUM_EVENTS; ev++) {
        uint64_t bits = prof_total_bits(prof, (prof_ev)ev);
        printf("  %-12s count = %-12" PRIu64 " bits = %-14" PRIu64
               " bytes = %.3f\n",
               prof_ev_name((prof_ev)ev), prof_total_count(prof, (prof_ev)ev),
               bits, bits_to_bytes(bits));
    }
}

int main(int argc, char **argv)
{
    const char *config_path = DEFAULT_CONFIG;
    const char *model_path = NULL;
    const char *out_dir = DEFAULT_OUT;
    const char *sets[MAX_SETS];
    int num_sets = 0;
    uint64_t ticks = DEFAULT_TICKS;
    ranc_config cfg;
    profiler_t prof;
    ranc_grid grid;
    ranc_model model;
    uint32_t row_bits, rows;
    int i, rc, ok = 1, not_impl = 0, write_events = 1;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) {
            usage(argv[0]);
            return 0;
        } else if (strcmp(a, "--config") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            config_path = argv[++i];
        } else if (strcmp(a, "--model") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            model_path = argv[++i];
        } else if (strcmp(a, "--set") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            if (num_sets >= MAX_SETS) {
                fprintf(stderr, "loi: qua nhieu --set (toi da %d)\n", MAX_SETS);
                return EXIT_ARGS;
            }
            sets[num_sets++] = argv[++i];
        } else if (strcmp(a, "--ticks") == 0) {
            const char *v;
            char *end = NULL;
            unsigned long long n;
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            v = argv[++i];
            errno = 0;
            n = strtoull(v, &end, 10);
            if (v[0] < '0' || v[0] > '9' || errno != 0 || *end != '\0') {
                fprintf(stderr, "loi: --ticks '%s' khong phai so nguyen khong am\n", v);
                return EXIT_ARGS;
            }
            ticks = (uint64_t)n;
        } else if (strcmp(a, "--out") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            out_dir = argv[++i];
        } else if (strcmp(a, "--no-events") == 0) {
            write_events = 0;
        } else {
            fprintf(stderr, "loi: tuy chon khong ro '%s'\n", a);
            usage(argv[0]);
            return EXIT_ARGS;
        }
    }

    /* 1. Cau hinh: mac dinh -> file JSON -> cac --set */
    ranc_config_default(&cfg);
    rc = ranc_config_load_json(&cfg, config_path);
    if (rc != RANC_OK) {
        fprintf(stderr, "loi: khong doc duoc cau hinh '%s': %s\n",
                config_path, ranc_status_str(rc));
        return 1;
    }
    for (i = 0; i < num_sets; i++) {
        rc = ranc_config_set_kv(&cfg, sets[i]);
        if (rc != RANC_OK) {
            fprintf(stderr, "loi: --set '%s': %s (khoa khong ton tai hoac gia tri sai)\n",
                    sets[i], ranc_status_str(rc));
            return 1;
        }
    }
    rc = ranc_config_validate(&cfg);
    if (rc != RANC_OK) {
        fprintf(stderr, "loi: cau hinh khong hop le: %s\n", ranc_status_str(rc));
        return 1;
    }

    row_bits = csram_row_bits(&cfg);
    rows = core_sram_max_rows(&cfg);
    printf("ranc_sim: cau hinh %s\n", config_path);
    printf("  luoi core       : %" PRIu32 " x %" PRIu32 " (%" PRIu32 " core)\n",
           cfg.num_cores_x, cfg.num_cores_y, cfg.num_cores_x * cfg.num_cores_y);
    printf("  core            : %" PRIu32 " axon, %" PRIu32 " neuron, %" PRIu32
           " trong so, %" PRIu32 " bit, T = %" PRIu32 "\n",
           cfg.num_axons, cfg.num_neurons, cfg.num_weights, cfg.bits,
           cfg.max_tick_offset);
    printf("  dong CSRAM      : %" PRIu32 " bit (%.3f byte)\n",
           row_bits, bits_to_bytes(row_bits));
    printf("  dung luong SRAM : %" PRIu32 " byte -> so dong SRAM = %" PRIu32 "\n",
           cfg.sram_capacity_bytes, rows);
    if (!ranc_config_sram_fits(&cfg)) {
        printf("canh bao: SRAM %" PRIu32 " byte chi chua %" PRIu32
               " dong (%" PRIu32 " bit/dong) < num_neurons = %" PRIu32 ";\n"
               "          model dung qua %" PRIu32 " neuron/core se bi tu choi khi nap\n",
               cfg.sram_capacity_bytes, rows, row_bits, cfg.num_neurons, rows);
    }
    printf("  chien luoc      : row_scan=%s axon_scan=%s writeback=%s"
           " skip_idle_cores=%" PRIu32 "\n",
           ranc_row_scan_name(cfg.row_scan), ranc_axon_scan_name(cfg.axon_scan),
           ranc_writeback_name(cfg.writeback), cfg.skip_idle_cores);
    printf("  mo phong        : %" PRIu64 " tick, ket qua -> %s\n", ticks, out_dir);
    fflush(stdout);

    /* 2. Khoi tao profiler + luoi core */
    rc = prof_init(&prof, cfg.num_cores_x * cfg.num_cores_y);
    if (rc != RANC_OK) {
        fprintf(stderr, "loi: khoi tao profiler: %s\n", ranc_status_str(rc));
        return 1;
    }
    rc = grid_init(&grid, &cfg, &prof);
    if (rc != RANC_OK) {
        fprintf(stderr, "loi: khoi tao luoi core: %s\n", ranc_status_str(rc));
        prof_free(&prof);
        return 1;
    }

    /* 3. Nap mo hinh (neu co) va chay mo phong */
    model_init(&model);
    if (model_path != NULL) {
        rc = model_json_load(&model, &grid, &cfg, model_path);
        if (rc == RANC_OK) {
            printf("model_json_load: ok (%" PRIu32 " core, %" PRIu64 " packet trong %"
                   PRIu32 " tick, output bus (%" PRIu32 ",%" PRIu32 ") x %" PRIu32 ")\n",
                   model.num_cores, model_num_packets(&model), model.num_ticks,
                   model.out_x, model.out_y, model.num_outputs);
        } else {
            fprintf(stderr, "loi: model_json_load that bai: %s (ma %d)\n     %s\n",
                    ranc_status_str(rc), rc, model.error);
            ok = 0;
        }
    } else {
        printf("model_json_load: bo qua (khong co --model, luoi rong)\n");
    }
    if (ok && write_events) {
        char ev_path[1024];
        rc = sim_make_dir(out_dir);
        if (rc == RANC_OK) {
            rc = sim_join_path(ev_path, sizeof(ev_path), out_dir, "events.csv");
        }
        if (rc == RANC_OK) {
            rc = prof_open_events(&prof, ev_path);
        }
        if (rc != RANC_OK) {
            fprintf(stderr, "loi: khong tao duoc %s/events.csv: %s\n", out_dir,
                    ranc_status_str(rc));
            ok = 0;
        }
    }
    if (ok) {
        ok = report("sim_run",
                    sim_run(&grid, &cfg, &prof, &model, ticks, out_dir),
                    &not_impl);
    }
    if (ok) {
        print_totals(&prof, out_dir);
    }
    fflush(stdout);

    model_free(&model);
    grid_free(&grid);
    prof_free(&prof);
    if (!ok) {
        return 1;
    }
    return not_impl ? EXIT_NOT_IMPL : 0;
}
