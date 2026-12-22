"""Thi nghiem kien truc E1/E2 (T34): so compute unit va kich thuoc tile, tren
model MNIST da huan luyen (mnist_output/mnist_config_1.json).

Cach dung (tu thu muc goc repo, sau khi `make`; can data/mnist):
    python scripts/sweep_arch.py                 # 100 anh
    python scripts/sweep_arch.py --images 20     # it anh hon, de thu nhanh

Doi cac diem quet: sua CU, TILES, E1_TILE, E2_CU ngay ben duoi.

Ghi results/arch/:
  baseline.csv       cau hinh RANC goc (row_scan = all, tile 1 x 256, 1 CU)
  compute_sweep.csv  E1: doi so compute unit P, tile co dinh
  tile_sweep.csv     E2: doi tile n x n, P co dinh, axon_scan = all va active
  *.svg              do thi
Cot them so voi benchmark.csv: images, correct, output_same (output.txt giong
baseline tung byte), status. Chi dung thu vien chuan cua Python.
"""
import csv
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from plot import line_chart  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIM = os.path.join(ROOT, "build", "ranc_sim.exe" if os.name == "nt" else "ranc_sim")
MNIST = os.path.join(ROOT, "data", "mnist", "t10k-images-idx3-ubyte")
MODEL = os.path.join("mnist_output", "mnist_config_1.json")
OUT = os.path.join(ROOT, "results", "arch")
TMP = os.path.join(ROOT, "build", "sweep_arch")

CU = [1, 2, 4, 8, 16, 32]              # E1: so compute unit
E1_TILE = (32, 32)                     # E1: tile co dinh
TILES = [8, 16, 32, 64, 128, 256]      # E2: tile n x n
E2_CU = 4                              # E2: so compute unit co dinh
COMMON = {"row_scan": "used"}          # chi quet dong co neuron


def arg(name, default):
    if name in sys.argv:
        return sys.argv[sys.argv.index(name) + 1]
    return default


def run(job):
    """Chay mot cau hinh; tra dong benchmark (dict) + noi dung output.txt."""
    label, sets, images = job
    out = os.path.join(TMP, label.replace(":", "_"))
    os.makedirs(out, exist_ok=True)
    bench = os.path.join(out, "bench.csv")
    if os.path.exists(bench):
        os.remove(bench)
    cmd = [SIM, "--model", MODEL, "--mnist", MNIST, "--images", str(images),
           "--no-events", "--out", out, "--bench", bench, "--label", label]
    for k, v in sets.items():
        cmd += ["--set", "%s=%s" % (k, v)]
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit("LOI %s (ma %d):\n%s" % (label, r.returncode, r.stderr))
    m = re.search(r"du doan: (\d+)/\d+ anh, dung (\d+)", r.stdout)
    if m is None or int(m.group(1)) != images:
        sys.exit("LOI %s: thieu du doan (can ca file nhan trong data/mnist)" % label)
    with open(bench, newline="") as f:
        row = next(csv.DictReader(f))
    row["images"], row["correct"], row["status"] = images, int(m.group(2)), "ok"
    with open(os.path.join(out, "output.txt"), "rb") as f:
        return row, f.read()


def write_csv(name, rows):
    with open(os.path.join(OUT, name), "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator="\n")
        w.writeheader()
        w.writerows(rows)


def table(rows, base):
    print("%-22s %9s %9s %9s %9s %11s %8s %6s %5s" % (
        "cau hinh", "load", "compute", "store", "KB doc", "chu ky/tick",
        "nhanh", "CU ban", "dung"))
    for r in rows:
        cyc = int(r["sim_cycles"])
        util = 100.0 * int(r["cu_busy"]) / (
            int(r["compute_cycles"]) * int(r["num_compute_units"]))
        print("%-22s %9s %9s %9s %9.0f %11.0f %7.2fx %5.0f%% %5d%s" % (
            r["label"], r["load_calls"], r["compute_calls"], r["store_calls"],
            int(r["SRAM_READ_bits"]) / 8192, cyc / int(r["ticks"]), base / cyc,
            util, r["correct"], "" if r["output_same"] == "yes" else "  KHAC OUTPUT"))


def main():
    images = int(arg("--images", "100"))
    if not os.path.exists(SIM):
        sys.exit("chua build: chay `make` truoc")
    if not os.path.exists(MNIST):
        sys.exit("thieu %s (xem README, muc MNIST)" % os.path.relpath(MNIST, ROOT))
    os.makedirs(OUT, exist_ok=True)

    jobs = [("baseline:ranc", {})]
    for p in CU:
        jobs.append(("cu:%d" % p, dict(COMMON, num_compute_units=p,
                     tile_neurons=E1_TILE[0], tile_axons=E1_TILE[1])))
    for scan in ("all", "active"):
        for n in TILES:
            jobs.append(("tile:%dx%d-%s" % (n, n, scan), dict(
                COMMON, num_compute_units=E2_CU, tile_neurons=n, tile_axons=n,
                axon_scan=scan)))
    print("%d lan chay, moi lan %d anh" % (len(jobs), images))
    with ThreadPoolExecutor(max(1, (os.cpu_count() or 2) - 1)) as ex:
        res = list(ex.map(run, [j + (images,) for j in jobs]))
    for row, out in res:
        row["output_same"] = "yes" if out == res[0][1] else "no"
    rows = [r for r, _ in res]
    base = rows[:1]
    e1 = [r for r in rows if r["label"].startswith("cu:")]
    e2 = [r for r in rows if r["label"].startswith("tile:")]
    write_csv("baseline.csv", base)
    write_csv("compute_sweep.csv", e1)
    write_csv("tile_sweep.csv", e2)

    cyc0 = int(base[0]["sim_cycles"])
    table(base, cyc0)
    print("\nE1: tile %d x %d" % E1_TILE)
    table(e1, cyc0)
    print("\nE2: %d compute unit" % E2_CU)
    table(e2, cyc0)

    def col(rs, key, scale=1.0):
        return [int(r[key]) * scale for r in rs]

    al, ac = e2[:len(TILES)], e2[len(TILES):]
    ticks = int(base[0]["ticks"])
    note = "model MNIST da huan luyen, %d anh, row_scan = used" % images
    c1 = col(e1, "sim_cycles")
    line_chart(os.path.join(OUT, "cu_speedup.svg"),
               "Toc do theo so compute unit (E1)",
               "tile %d x %d; %s; mo hinh chu ky" % (E1_TILE + (note,)),
               "so compute unit moi core (P)", "nhanh hon P = %d (lan)" % CU[0], CU,
               [("ly tuong", [p / CU[0] for p in CU]),
                ("mo phong", [round(c1[0] / c, 1) for c in c1])], unit="lan")
    line_chart(os.path.join(OUT, "tile_calls.svg"),
               "So lan goi load / compute / store theo tile (E2)",
               "axon_scan = all; %s; truc y log" % note,
               "canh tile n (n neuron x n axon)", "so lan goi", TILES,
               [("load = compute", col(al, "load_calls")),
                ("store", col(al, "store_calls"))], unit="lan goi", logy=True)
    line_chart(os.path.join(OUT, "tile_bits.svg"),
               "Bit doc SRAM theo tile (E2)", note,
               "canh tile n (n neuron x n axon)", "bit SRAM_READ", TILES,
               [("scan=all", col(al, "SRAM_READ_bits")),
                ("scan=active", col(ac, "SRAM_READ_bits"))])
    line_chart(os.path.join(OUT, "tile_cycles.svg"),
               "Chu ky mo phong moi tick theo tile (E2)",
               "%d compute unit; %s" % (E2_CU, note),
               "canh tile n (n neuron x n axon)", "chu ky / tick", TILES,
               [("scan=all", col(al, "sim_cycles", 1.0 / ticks)),
                ("scan=active", col(ac, "sim_cycles", 1.0 / ticks))],
               unit="chu ky")
    print("\nghi %s" % os.path.relpath(OUT, ROOT))
    if any(r["output_same"] != "yes" for r in rows):
        sys.exit("LOI: co cau hinh lam doi output")


if __name__ == "__main__":
    main()
