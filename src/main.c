#include "bench.h"
#include "core_sram.h"
#include "grid.h"
#include "input_map.h"
#include "model_json.h"
#include "predict.h"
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
            "  --mnist <file>     file IDX anh MNIST: anh k -> packet o tick k\n"
            "                     (anh xa config 1; ket qua anh k o dong k+3\n"
            "                     cua output.txt)\n"
            "  --first <k>        bat dau tu anh thu k (mac dinh 0)\n"
            "  --images <n>       so anh (mac dinh 1); khong co --ticks thi\n"
            "                     ticks = n + 2\n"
            "  --meta <file>      model_meta.json (mac dinh: meta config 1)\n"
            "  --labels <file>    file IDX nhan (mac dinh: doan tu ten file anh);\n"
            "                     co output bus thi in lop du doan moi anh, do\n"
            "                     chinh xac, ghi <out>/predictions.csv\n"
            "  --latency <L>      so lop cua mang = so tick tu luc bom anh den luc\n"
            "                     spike ra output bus (mac dinh 2, config 1)\n"
            "  --bench <file>     them 1 dong (tham so + tong so dem) vao file CSV\n"
            "  --label <ten>      nhan cua dong benchmark (mac dinh 'run')\n"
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

/* Them packet cua cac anh MNIST vao model (anh k -> tick k). */
static int load_mnist(ranc_model *model, const ranc_config *cfg,
                      const char *path, const ranc_model_meta *meta,
                      uint32_t first, uint32_t count)
{
    uint8_t *px = NULL;
    uint32_t num_px = 0;
    int rc;

    rc = input_map_load_idx(path, first, count, &px, &num_px);
    if (rc != RANC_OK) {
        fprintf(stderr, "loi: khong doc duoc anh MNIST '%s' (anh %u..%u): %s\n",
                path, (unsigned)first, (unsigned)(first + count - 1u),
                ranc_status_str(rc));
        return 0;
    }
    rc = input_map_images(model, meta, cfg, px, num_px, count, 0);
    free(px);
    if (rc != RANC_OK) {
        fprintf(stderr, "loi: anh xa anh -> packet: %s\n", ranc_status_str(rc));
        return 0;
    }
    printf("mnist: %u anh (tu anh %u) -> %" PRIu64 " packet\n",
           (unsigned)count, (unsigned)first, model_num_packets(model));
    return 1;
}

/* Doc nhan; khong co --labels thi doan ten file nhan tu file anh
 * (...-images-idx3-ubyte -> ...-labels-idx1-ubyte). Tra NULL neu khong co. */
static uint8_t *load_labels(const char *images, const char *labels_path,
                            uint32_t first, uint32_t count)
{
    char guess[1024];
    const char *pos;
    uint8_t *lbl;
    if (labels_path == NULL) {
        pos = strstr(images, "images-idx3-ubyte");
        if (pos == NULL || strlen(images) >= sizeof(guess)) {
            return NULL;
        }
        memcpy(guess, images, (size_t)(pos - images));
        strcpy(guess + (pos - images), "labels-idx1-ubyte");
        strcat(guess, pos + strlen("images-idx3-ubyte"));
        labels_path = guess;
    }
    lbl = (uint8_t *)malloc(count);
    if (lbl != NULL &&
        input_map_load_idx_labels(labels_path, first, count, lbl) != RANC_OK) {
        free(lbl);
        lbl = NULL;
    }
    if (lbl != NULL) {
        printf("mnist: nhan lay tu %s\n", labels_path);
    }
    return lbl;
}

/* Tim o output bus trong luoi (NULL neu khong co). */
static const ranc_core *grid_output_bus(const ranc_grid *g)
{
    uint32_t i;
    for (i = 0; i < grid_num_cores(g); i++) {
        if (g->cores[i].is_output_bus) {
            return &g->cores[i];
        }
    }
    return NULL;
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
    for (ev = 0; ev < BENCH_NUM_GROUPS; ev++) {
        uint64_t bits = bench_group_bits(prof, (bench_group)ev);
        printf("  nhom %-7s count = %-12" PRIu64 " bits = %-14" PRIu64
               " bytes = %.3f\n",
               bench_group_name((bench_group)ev),
               bench_group_count(prof, (bench_group)ev), bits,
               bits_to_bytes(bits));
    }
    for (ev = 0; ev < PROF_NUM_CALLS; ev++) {
        printf("  %-7s call  count = %-12" PRIu64 " chu ky = %" PRIu64 "\n",
               prof_call_name((prof_call_kind)ev),
               prof_total_calls(prof, (prof_call_kind)ev),
               prof_total_cycles(prof, (prof_call_kind)ev));
    }
    printf("  chu ky mo phong (core cham nhat moi tick) = %" PRIu64 "\n",
           prof_sim_cycles(prof));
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
    int i, rc, ok = 1, not_impl = 0, write_events = 1, ticks_given = 0;
    const char *mnist_path = NULL;
    const char *meta_path = NULL;
    const char *bench_path = NULL;
    const char *labels_path = NULL;
    uint32_t latency = 2;
    ranc_model_meta meta;
    uint8_t *labels = NULL;
    predictor pred;
    FILE *pred_fp = NULL;
    int use_pred = 0;
    const char *bench_label = "run";
    uint32_t mnist_first = 0, mnist_count = 1;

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
            ticks_given = 1;
        } else if (strcmp(a, "--out") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            out_dir = argv[++i];
        } else if (strcmp(a, "--no-events") == 0) {
            write_events = 0;
        } else if (strcmp(a, "--mnist") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            mnist_path = argv[++i];
        } else if (strcmp(a, "--bench") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            bench_path = argv[++i];
        } else if (strcmp(a, "--label") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            bench_label = argv[++i];
        } else if (strcmp(a, "--labels") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            labels_path = argv[++i];
        } else if (strcmp(a, "--latency") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            latency = (uint32_t)strtoul(argv[++i], NULL, 10);
            if (latency == 0 || latency > 1000u) {
                fprintf(stderr, "loi: --latency phai trong [1, 1000]\n");
                return EXIT_ARGS;
            }
        } else if (strcmp(a, "--meta") == 0) {
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            meta_path = argv[++i];
        } else if (strcmp(a, "--first") == 0 || strcmp(a, "--images") == 0) {
            const char *v;
            char *end = NULL;
            unsigned long n;
            if (!need_value(i, argc, a)) return EXIT_ARGS;
            v = argv[++i];
            errno = 0;
            n = strtoul(v, &end, 10);
            if (v[0] < '0' || v[0] > '9' || errno != 0 || *end != '\0' ||
                n > 1000000ul) {
                fprintf(stderr, "loi: %s '%s' khong hop le\n", a, v);
                return EXIT_ARGS;
            }
            if (a[2] == 'f') {
                mnist_first = (uint32_t)n;
            } else {
                mnist_count = (uint32_t)n;
            }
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
    printf("  tile            : %" PRIu32 " neuron x %" PRIu32 " axon, %" PRIu32
           " compute unit/core\n",
           cfg.tile_neurons, ranc_config_tile_axons(&cfg),
           cfg.num_compute_units);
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
    model_meta_config1(&meta);
    if (ok && meta_path != NULL) {
        rc = model_meta_load(&meta, meta_path);
        if (rc != RANC_OK) {
            fprintf(stderr, "loi: khong doc duoc meta '%s': %s\n", meta_path,
                    ranc_status_str(rc));
            ok = 0;
        }
    }
    if (ok && mnist_path != NULL && model_num_packets(&model) > 0) {
        /* vd mnist_output/mnist_config_1.json co san packet cua 100 anh dau:
         * giu lai thi anh bi bom trung, sai han khi --first khac 0. */
        printf("mnist: bo %" PRIu64 " packet co san trong model, dung anh --mnist\n",
               model_num_packets(&model));
        model_clear_packets(&model);
    }
    if (ok && mnist_path != NULL) {
        ok = load_mnist(&model, &cfg, mnist_path, &meta, mnist_first,
                        mnist_count);
        if (ok && !ticks_given) {
            ticks = (uint64_t)mnist_count + latency;
            printf("mnist: khong co --ticks -> chay %" PRIu64 " tick\n", ticks);
        }
    }
    if (ok && mnist_path != NULL && grid_output_bus(&grid) != NULL) {
        char pp[1024];
        labels = load_labels(mnist_path, labels_path, mnist_first, mnist_count);
        rc = sim_make_dir(out_dir);
        if (rc == RANC_OK) {
            rc = sim_join_path(pp, sizeof(pp), out_dir, "predictions.csv");
        }
        if (rc == RANC_OK) {
            pred_fp = fopen(pp, "wb");
            rc = pred_fp == NULL ? RANC_ERR_IO : RANC_OK;
        }
        if (rc == RANC_OK) {
            rc = predictor_init(&pred, &meta, grid_output_bus(&grid)->num_outputs,
                                mnist_first, mnist_count, latency, labels,
                                pred_fp);
        }
        if (rc != RANC_OK) {
            fprintf(stderr, "loi: khoi tao du doan: %s\n", ranc_status_str(rc));
            ok = 0;
        } else {
            pred.verbose = mnist_count <= 20u;
            use_pred = 1;
        }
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
                    sim_run_dir_hook(&grid, &cfg, &prof, &model, ticks, out_dir,
                                     use_pred ? predict_hook : NULL,
                                     use_pred ? (void *)&pred : NULL),
                    &not_impl);
    }
    if (ok && use_pred) {
        printf("du doan: %u/%u anh", (unsigned)pred.done, (unsigned)mnist_count);
        if (labels != NULL) {
            printf(", dung %u -> do chinh xac %.2f%%", (unsigned)pred.correct,
                   100.0 * predictor_accuracy(&pred));
        }
        printf(" (%s/predictions.csv)\n", out_dir);
        if (pred.done < mnist_count) {
            printf("canh bao: %u anh chua co ket qua (tang --ticks hoac kiem tra "
                   "--latency)\n", (unsigned)(mnist_count - pred.done));
        }
    }
    if (ok) {
        char pc_path[1024];
        print_totals(&prof, out_dir);
        rc = sim_join_path(pc_path, sizeof(pc_path), out_dir, "per_core.csv");
        if (rc == RANC_OK) {
            rc = bench_write_per_core(pc_path, &prof, cfg.num_cores_x);
        }
        if (rc == RANC_OK) {
            rc = sim_join_path(pc_path, sizeof(pc_path), out_dir, "calls.csv");
        }
        if (rc == RANC_OK) {
            rc = bench_write_calls(pc_path, &prof, cfg.num_cores_x);
        }
        if (rc != RANC_OK) {
            fprintf(stderr, "loi: ghi %s/per_core.csv, calls.csv: %s\n", out_dir,
                    ranc_status_str(rc));
            ok = 0;
        }
    }
    if (ok && bench_path != NULL) {
        rc = bench_append(bench_path, bench_label, &cfg, ticks, &prof);
        if (rc != RANC_OK) {
            fprintf(stderr, "loi: ghi benchmark '%s': %s\n", bench_path,
                    ranc_status_str(rc));
            ok = 0;
        } else {
            printf("benchmark: them dong '%s' vao %s\n", bench_label, bench_path);
        }
    }
    fflush(stdout);

    if (use_pred) {
        predictor_free(&pred);
    }
    if (pred_fp != NULL) {
        fclose(pred_fp);
    }
    free(labels);
    model_free(&model);
    grid_free(&grid);
    prof_free(&prof);
    if (!ok) {
        return 1;
    }
    return not_impl ? EXIT_NOT_IMPL : 0;
}
