"""Quet tham so (T35/T36): chay build/ranc_sim nhieu lan voi --set, gom so
dem vao results/benchmark.csv, roi ve do thi (scripts/plot.py).

Cach dung (tu thu muc goc repo, sau khi `make`):
    python scripts/sweep.py            # chay het, ghi results/
    python scripts/sweep.py --quick    # it diem hon, de thu nhanh

Cac nhom thi nghiem (cot 'label' = <nhom>:<gia tri>):
  axons    : num_axons A = 64..1024, N = 256            (rand_s1, 20 tick)
  neurons  : num_neurons N = 64..1024, A = 256          (rand_s1, 20 tick)
  baseline : cau hinh goc                               (MNIST)
  bits     : do rong truong so bits = 9..16             (MNIST)
  sram     : N = so dong vua SRAM, row_scan = all va used (MNIST)
  strategy : row_scan x writeback x skip_idle_cores     (MNIST)
MNIST = model da huan luyen (mnist_output/mnist_config_1.json), 100 anh dau;
can data/mnist (xem README). Hai nhom dau dung model ngau nhien vi model da
huan luyen can du 256 axon va 250 neuron, khong chay duoc voi 64 hay 128.
Ghi them results/sram_fit.csv: giu N = 256, chi doi dung luong SRAM, xem model
co nap duoc khong.
Chi dung thu vien chuan cua Python.
"""
import csv
import hashlib
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIM = os.path.join(ROOT, "build", "ranc_sim.exe" if os.name == "nt" else "ranc_sim")
RESULTS = os.path.join(ROOT, "results")
BENCH = os.path.join(RESULTS, "benchmark.csv")
SRAM_FIT = os.path.join(RESULTS, "sram_fit.csv")
MODEL = os.path.join("mnist_output", "mnist_config_1.json")
MNIST = os.path.join(ROOT, "data", "mnist", "t10k-images-idx3-ubyte")


def ceil_log2(x):
    return 0 if x <= 1 else (x - 1).bit_length()


def row_bits(A, bits=9, W=4, T=16):
    return A + bits * (5 + W) + 1 + 2 * bits + ceil_log2(A) + ceil_log2(T)


def sram_for(N, A, bits=9):
    return (N * row_bits(A, bits) + 7) // 8


def run(label, sets, model, ticks=None, extra=()):
    out_dir = os.path.join(ROOT, "build", "sweep", label.replace(":", "_"))
    cmd = [SIM, "--model", model, "--no-events", "--out", out_dir,
           "--bench", BENCH, "--label", label]
    if ticks is not None:
        cmd += ["--ticks", str(ticks)]
    for k, v in sets.items():
        cmd += ["--set", "%s=%s" % (k, v)]
    cmd += list(extra)
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if r.returncode != 0:
        print("  LOI %s (ma %d):\n%s" % (label, r.returncode, r.stderr.strip()))
        return None
    with open(os.path.join(out_dir, "output.txt"), "rb") as f:
        digest = hashlib.sha1(f.read()).hexdigest()[:10]
    print("  ok  %-28s output %s" % (label, digest))
    return digest


def sram_fit(caps, mnist):
    """Giu N = 256, chi doi dung luong SRAM: nap duoc model khong?"""
    rows = []
    for cap in caps:
        cmd = [SIM, "--model", MODEL, "--no-events", "--out",
               os.path.join(ROOT, "build", "sweep", "fit_%d" % cap),
               "--set", "sram_capacity_bytes=%d" % cap] + mnist
        r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
        m = re.search(r"dung (\d+) ->", r.stdout)
        if r.returncode == 0 and m:
            status, correct = "ok", m.group(1)
        elif "capacity exceeded" in r.stderr:
            status, correct = "khong nap duoc", ""
        else:
            sys.exit("LOI sram_fit %d:\n%s" % (cap, r.stderr))
        rows.append([cap, cap * 8 // row_bits(256), 250, status, correct])
        print("  %6d byte: %4d dong, %s %s" % (cap, rows[-1][1], status, correct))
    with open(SRAM_FIT, "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["sram_capacity_bytes", "sram_rows", "rows_needed", "status",
                    "correct"])
        w.writerows(rows)


def main():
    quick = "--quick" in sys.argv
    if not os.path.exists(SIM):
        sys.exit("chua build: chay `make` truoc")
    if not os.path.exists(MNIST):
        sys.exit("thieu %s (xem README, muc MNIST)" % os.path.relpath(MNIST, ROOT))
    os.makedirs(RESULTS, exist_ok=True)
    if os.path.exists(BENCH):
        os.remove(BENCH)
    rand = os.path.join("fixtures", "rand_s1.json")
    T = 20
    mnist = ["--mnist", MNIST, "--images", "100"]

    print("[axons]")
    for A in ([64, 256, 1024] if quick else [64, 128, 256, 512, 1024]):
        run("axons:%d" % A, {"num_axons": A, "num_neurons": 256,
                             "sram_capacity_bytes": sram_for(256, A)}, rand, T)

    print("[neurons]")
    for N in ([64, 256, 1024] if quick else [64, 128, 256, 512, 1024]):
        run("neurons:%d" % N, {"num_neurons": N,
                               "sram_capacity_bytes": sram_for(N, 256)}, rand, T)

    print("[baseline]")
    run("baseline:ranc", {}, MODEL, None, mnist)

    print("[bits]")
    for b in ([9, 16] if quick else [9, 10, 12, 14, 16]):
        run("bits:%d" % b, {"bits": b, "sram_capacity_bytes": sram_for(256, 256, b)},
            MODEL, None, mnist)

    print("[sram] giu N = 256, chi doi dung luong")
    sram_fit([4096, 8192, 11776, 16384, 65536], mnist)

    print("[sram] N = so dong vua SRAM")
    for kb in ([11.5, 64] if quick else [11.5, 16, 32, 64]):
        cap = int(kb * 1024)
        rows = cap * 8 // row_bits(256)
        for scan in ("all", "used"):
            run("sram:%gKB-%s" % (kb, scan),
                {"sram_capacity_bytes": cap, "num_neurons": rows,
                 "row_scan": scan}, MODEL, None, mnist)

    print("[strategy]")
    digests = {}
    for scan in ("all", "used"):
        for wb in ("full_row", "potential"):
            for skip in (0, 1):
                label = "strategy:%s-%s-skip%d" % (scan, wb, skip)
                digests[label] = run(label, {"row_scan": scan, "writeback": wb,
                                             "skip_idle_cores": skip},
                                     MODEL, None, mnist)
    keep = set(d for k, d in digests.items() if d and k.endswith("skip0"))
    print("  row_scan/writeback giu nguyen output: %s"
          % ("CO" if len(keep) == 1 else "KHONG"))
    skip = set(d for k, d in digests.items() if d and k.endswith("skip1"))
    print("  skip_idle_cores=1 doi output: %s (neuron co leak >= 0 tu ban khi"
          " khong co spike)" % ("CO" if skip != keep else "KHONG"))

    print("ghi %s" % os.path.relpath(BENCH, ROOT))
    subprocess.run([sys.executable, os.path.join("scripts", "plot.py"), BENCH,
                    os.path.join(RESULTS, "plots")], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
