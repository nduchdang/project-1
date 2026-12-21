"""Demo (T43): chay baseline + 1 thi nghiem, luu lai moi thu de trinh bay.

Cach dung (tu thu muc goc repo):
    python scripts/demo.py [--images N] [--out results/demo]

Cac buoc:
  1. build (make) neu chua co build/ranc_sim;
  2. sinh model config 1 tong hop (scripts/gen_config1_model.py, seed 1);
  3. baseline: cau hinh goc, N anh MNIST (neu co data/mnist) hoac
     fixtures/rand_s1.json;
  4. thi nghiem: row_scan=used + writeback=potential, cung workload;
  5. so sanh: output.txt co giong nhau khong, bang so dem 2 lan chay,
     muc giam load/store/compute.
Thu muc ket qua (moi lan chay mot thu muc con theo thoi gian):
  <out>/<thoi gian>/{baseline,experiment}/  output.txt, summary.csv,
      per_core.csv, events.csv, predictions.csv (neu co), log.txt, config.json
  <out>/<thoi gian>/benchmark.csv, so_sanh.txt
"""
import csv
import filecmp
import json
import os
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIM = os.path.join(ROOT, "build", "ranc_sim.exe" if os.name == "nt" else "ranc_sim")
MNIST = os.path.join(ROOT, "data", "mnist", "t10k-images-idx3-ubyte")


def arg(name, default):
    if name in sys.argv:
        return sys.argv[sys.argv.index(name) + 1]
    return default


def run_case(name, sets, base_dir, workload, bench):
    out = os.path.join(base_dir, name)
    cmd = [SIM, "--out", out, "--bench", bench, "--label", name] + workload
    for k, v in sets.items():
        cmd += ["--set", "%s=%s" % (k, v)]
    print("$ " + " ".join(os.path.relpath(c, ROOT) if os.path.isabs(c) else c
                          for c in cmd))
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "log.txt"), "w", encoding="utf-8") as f:
        f.write(" ".join(cmd) + "\n\n" + r.stdout + r.stderr)
    # luu config da dung (mac dinh + cac --set) de tai tao
    with open(os.path.join(ROOT, "configs", "default.json"), encoding="utf-8") as f:
        cfg = json.load(f)
    cfg.update({k: (int(v) if str(v).isdigit() else v) for k, v in sets.items()})
    with open(os.path.join(out, "config.json"), "w", encoding="utf-8") as f:
        json.dump(cfg, f, indent=4)
        f.write("\n")
    if r.returncode != 0:
        print(r.stdout + r.stderr)
        sys.exit("loi khi chay %s (ma %d)" % (name, r.returncode))
    for line in r.stdout.splitlines():
        if line.startswith(("du doan", "mnist:", "model_json_load", "sim_run")):
            print("  " + line)
    return out


def main():
    n = int(arg("--images", "10"))
    out_root = os.path.join(ROOT, arg("--out", os.path.join("results", "demo")))
    if not os.path.exists(SIM):
        subprocess.run(["make"], cwd=ROOT, check=True)
    stamp = time.strftime("%Y%m%d-%H%M%S")
    base = os.path.join(out_root, stamp)
    os.makedirs(base, exist_ok=True)
    bench = os.path.join(base, "benchmark.csv")

    if os.path.exists(MNIST):
        model = os.path.join(ROOT, "build", "config1_synth.json")
        subprocess.run([sys.executable, os.path.join(ROOT, "scripts",
                        "gen_config1_model.py"), "1", model], check=True)
        workload = ["--model", model, "--mnist", MNIST, "--images", str(n)]
        desc = "%d anh MNIST, model config 1 tong hop" % n
    else:
        workload = ["--model", os.path.join("fixtures", "rand_s1.json"),
                    "--ticks", "20"]
        desc = "fixtures/rand_s1.json, 20 tick (khong co data/mnist)"
    print("workload: " + desc)

    b = run_case("baseline", {}, base, workload, bench)
    e = run_case("experiment", {"row_scan": "used", "writeback": "potential"},
                 base, workload, bench)

    rows = {r["label"]: r for r in csv.DictReader(open(bench, newline=""))}
    same = filecmp.cmp(os.path.join(b, "output.txt"),
                       os.path.join(e, "output.txt"), shallow=False)
    lines = ["Workload: " + desc,
             "Thi nghiem: row_scan=used, writeback=potential (so voi cau hinh goc)",
             "output.txt giong nhau: %s" % ("CO" if same else "KHONG"), "",
             "%-14s %16s %16s %8s" % ("", "baseline", "experiment", "ti le")]
    keys = [("SRAM_READ", "count"), ("SRAM_WRITE", "bits"), ("OP_AND", "count"),
            ("OP_ADD", "count"), ("PKT_HOP", "count"), ("load", "bits"),
            ("store", "bits"), ("compute", "count"), ("comm", "bits")]
    for ev, unit in keys:
        k = "%s_%s" % (ev, unit)
        x, y = int(rows["baseline"][k]), int(rows["experiment"][k])
        lines.append("%-14s %16s %16s %7.1f%%" % ("%s (%s)" % (ev, unit),
                     "{:,}".format(x), "{:,}".format(y), 100.0 * y / x if x else 0))
    text = "\n".join(lines) + "\n"
    with open(os.path.join(base, "so_sanh.txt"), "w", encoding="utf-8") as f:
        f.write(text)
    shutil.copy(os.path.join(ROOT, "configs", "default.json"),
                os.path.join(base, "default.json"))
    print()
    print(text)
    print("ket qua luu o %s" % os.path.relpath(base, ROOT))


if __name__ == "__main__":
    main()
