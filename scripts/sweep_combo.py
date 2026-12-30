"""Ket hop cac thay doi: bang cong don, quet cheo + Pareto, chay 10.000 anh.

Cach dung (tu thu muc goc repo, sau khi `make`; can data/mnist):
    python scripts/sweep_combo.py            # ca ba phan
    python scripts/sweep_combo.py --no-final # bo phan 10.000 anh

Ghi results/combo/:
  steps.csv   them tung thay doi mot, 100 anh
  cross.csv   chien luoc x tile x compute unit, 100 anh; cot pareto = 1 neu
              khong cau hinh nao vua it chu ky hon vua it bit SRAM hon
  final.csv   cau hinh goc va cau hinh cuoi, 10.000 anh
  *.svg       do thi
Moi cau hinh phai cho output.txt giong cau hinh goc, neu khong thi bao loi.

Cau hinh cuoi: nhanh nhat trong ngan sach phan cung MAX_CU va MAX_BUF. Hai so
nay la gia dinh, sua ngay ben duoi. Khong dat gioi han thi 32 compute unit
luon thang vi chu ky chua tinh dien tich.
"""
import hashlib
import os
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sweep_arch as sa  # noqa: E402
from plot import bar_chart, scatter_chart  # noqa: E402

sa.OUT = os.path.join(sa.ROOT, "results", "combo")
CU = [1, 2, 4, 8, 16, 32]
TILES = [8, 16, 32, 64, 128, 256]
MAX_CU = 8        # so compute unit toi da moi core
MAX_BUF = 1024    # bo dem tile toi da moi core (byte)

STEPS = [
    ("goc", "gốc", {}),
    ("used", "+ chỉ đọc dòng có neuron", {"row_scan": "used"}),
    ("potential", "+ chỉ ghi điện thế", {"writeback": "potential"}),
    ("tile32", "+ tile 32 × 32", {"tile_neurons": 32, "tile_axons": 32}),
    ("active", "+ bỏ tile không có spike", {"axon_scan": "active"}),
    ("cu8", "+ 8 compute unit", {"num_compute_units": 8}),
]


def run(job):
    """Nhu sweep_arch.run nhung chi giu hash cua output."""
    row, out = sa.run(job)
    row["output_sha1"] = hashlib.sha1(out).hexdigest()[:10]
    row["sram_bits"] = int(row["SRAM_READ_bits"]) + int(row["SRAM_WRITE_bits"])
    # bo dem: phan ket noi cua tile + phan tham so cua moi dong
    tn, ta = int(row["tile_neurons"]), int(row["tile_axons"])
    param = int(row["row_bits"]) - int(row["num_axons"])
    row["tile_buffer_bytes"] = tn * (ta + param) // 8
    return row


def run_all(jobs):
    with ThreadPoolExecutor(max(1, (os.cpu_count() or 2) - 1)) as ex:
        rows = list(ex.map(run, jobs))
    base = rows[0]
    for r in rows:
        r["output_same"] = "yes" if r["output_sha1"] == base["output_sha1"] else "no"
        if r["output_same"] != "yes":
            sys.exit("LOI: %s lam doi output" % r["label"])
    return rows


def show(rows):
    b = rows[0]
    print("%-34s %12s %8s %14s %8s %6s" % (
        "cau hinh", "chu ky", "nhanh", "bit SRAM", "giam", "dung"))
    for r in rows:
        print("%-34s %12d %7.2fx %14d %7.2fx %6d" % (
            r["label"], int(r["sim_cycles"]),
            int(b["sim_cycles"]) / int(r["sim_cycles"]), r["sram_bits"],
            b["sram_bits"] / r["sram_bits"], r["correct"]))


def steps(images):
    jobs, sets = [], {}
    for name, _, add in STEPS:
        sets = dict(sets, **add)
        jobs.append(("steps:" + name, sets, images))
    rows = run_all(jobs)
    sa.write_csv("steps.csv", rows)
    show(rows)
    labs = [s[1] for s in STEPS]
    note = "mỗi dòng thêm một thay đổi; model đã huấn luyện, %d ảnh" % images
    bar_chart(os.path.join(sa.OUT, "steps_sram.svg"),
              "Lưu lượng SRAM khi thêm từng thay đổi", note, "bit", labs,
              [r["sram_bits"] for r in rows])
    bar_chart(os.path.join(sa.OUT, "steps_cycles.svg"),
              "Chu kỳ mô phỏng khi thêm từng thay đổi", note, "chu kỳ", labs,
              [int(r["sim_cycles"]) for r in rows])


def cross(images):
    jobs = [("cross:goc", {}, images)]
    for scan in ("all", "used"):
        for wb in ("full_row", "potential"):
            for ax in ("all", "active"):
                for t in TILES:
                    for p in CU:
                        if p > t:
                            continue  # tile chi co t neuron de chia
                        jobs.append(("cross:%s-%s-%s-t%d-p%d" % (scan, wb, ax, t, p), {
                            "row_scan": scan, "writeback": wb, "axon_scan": ax,
                            "tile_neurons": t, "tile_axons": t,
                            "num_compute_units": p}, images))
    rows = run_all(jobs)

    def cost(r):
        return int(r["sim_cycles"]), r["sram_bits"]

    costs = set(cost(r) for r in rows)
    for r in rows:
        c = cost(r)
        r["pareto"] = int(not any(o != c and o[0] <= c[0] and o[1] <= c[1]
                                  for o in costs))
    ok = [r for r in rows[1:] if int(r["num_compute_units"]) <= MAX_CU
          and r["tile_buffer_bytes"] <= MAX_BUF]
    best = min(ok, key=cost)
    for r in rows:
        r["chosen"] = int(r is best)
    sa.write_csv("cross.csv", rows)
    front = sorted((r for r in rows if r["pareto"]), key=cost)
    print("%d cau hinh, output giong het nhau" % len(rows))
    show([rows[0]] + front + [best])

    def pt(r):
        return cost(r) + ("%s: %s chu kỳ, %s bit SRAM, bộ đệm %d byte" % (
            r["label"][6:], "{:,}".format(cost(r)[0]), "{:,}".format(cost(r)[1]),
            r["tile_buffer_bytes"]),)

    scatter_chart(
        os.path.join(sa.OUT, "pareto.svg"),
        "%d cấu hình: chu kỳ và lưu lượng SRAM" % len(rows),
        "model đã huấn luyện, %d ảnh; gần góc dưới bên trái là tốt" % images,
        "chu kỳ mô phỏng (trục log)", "bit đọc + ghi SRAM (trục log)",
        [pt(r) for r in rows], [pt(r) for r in front],
        [cost(rows[0]) + ("cấu hình gốc", pt(rows[0])[2]),
         cost(best) + ("chọn: tile %s × %s, %s compute unit" % (
             best["tile_neurons"], best["tile_axons"], best["num_compute_units"]),
             pt(best)[2])])
    return {k: best[k] for k in ("row_scan", "writeback", "axon_scan", "tile_neurons",
                                 "tile_axons", "num_compute_units")}


def main():
    if not os.path.exists(sa.SIM):
        sys.exit("chua build: chay `make` truoc")
    if not os.path.exists(sa.MNIST):
        sys.exit("thieu data/mnist (xem README, muc MNIST)")
    os.makedirs(sa.OUT, exist_ok=True)
    images = int(sa.arg("--images", "100"))
    print("[1] them tung thay doi, %d anh" % images)
    steps(images)
    print("\n[2] quet cheo, %d anh" % images)
    best = cross(images)
    print("cau hinh cuoi (toi da %d compute unit, bo dem %d byte): %s"
          % (MAX_CU, MAX_BUF, best))
    if "--no-final" not in sys.argv:
        print("\n[3] 10.000 anh")
        rows = run_all([("final:goc", {}, 10000), ("final:ket_hop", best, 10000)])
        sa.write_csv("final.csv", rows)
        show(rows)
    print("\nghi %s" % os.path.relpath(sa.OUT, sa.ROOT))


if __name__ == "__main__":
    main()
