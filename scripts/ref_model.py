"""Mo hinh tham chieu Python cho config 1 (T09/T33): tinh lai mang TeaLayer tu
file model, KHONG dung simulator, roi so voi output.txt tung spike mot.

Cach dung (tu thu muc goc repo):
    ./build/ranc_sim --model mnist_output/mnist_config_1.json \\
        --mnist data/mnist/t10k-images-idx3-ubyte --images 100 \\
        --no-events --out build/ref
    python scripts/ref_model.py build/ref/output.txt [--first 0]

Moi neuron TeaLayer (tea.py, nhanh suy luan): spike vao x thuoc {0,1},
    y = 1 neu tong(x_i * conn_i * w_i) + bias >= 0, nguoc lai y = 0.
Trong file model: w_i = weights[axons[i]], bias = leak - positive_threshold.
Lop 1 = cac core (j, 0) nhan lat cat j cua anh; lop 2 = core con lai.
Diem lop c = tong cong c, c + 10, ... ; hoa thi lay lop nho nhat.
Chi dung thu vien chuan cua Python.
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "data", "mnist")


def load_core(c):
    """Moi neuron -> (danh sach (weight, mask axon), bias, dich)."""
    out = []
    for conn, n in zip(c["connections"], c["neurons"]):
        masks = {}
        for i, on in enumerate(conn):
            if on:
                w = n["weights"][c["axons"][i]]
                masks[w] = masks.get(w, 0) | (1 << i)
        out.append((list(masks.items()), n["leak"] - n["positive_threshold"],
                    n["destination_axon"]))
    return out


def forward(layer, x):
    """x: so nguyen, bit i = spike cua axon i. Tra so nguyen spike dau ra."""
    y = 0
    for masks, bias, dst in layer:
        if sum(w * bin(x & m).count("1") for w, m in masks) + bias >= 0:
            y |= 1 << dst
    return y


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    first = int(sys.argv[sys.argv.index("--first") + 1]) if "--first" in sys.argv else 0
    with open(os.path.join(ROOT, "mnist_output", "mnist_config_1.json")) as f:
        model = json.load(f)
    with open(os.path.join(ROOT, "mnist_output", "model_meta.json")) as f:
        meta = json.load(f)
    cores = {tuple(c["coordinates"]): load_core(c) for c in model["cores"]}
    layer1 = [cores.pop((j, 0)) for j in range(len(meta["input_slices"]))]
    (layer2,) = cores.values()
    n_out = model["output_bus"]["num_outputs"]

    with open(sys.argv[1]) as f:
        lines = f.read().splitlines()[2:]  # anh k nam o dong k + 3
    # dong cuoi cung cua lan chay n + 2 tick ung voi anh n - 1
    with open(os.path.join(DATA, "t10k-images-idx3-ubyte"), "rb") as f:
        f.seek(16 + 784 * first)
        px = f.read(784 * len(lines))
    with open(os.path.join(DATA, "t10k-labels-idx1-ubyte"), "rb") as f:
        f.seek(8 + first)
        labels = f.read(len(lines))

    bad_spikes = bad_images = correct = 0
    for k, line in enumerate(lines):
        img = px[784 * k:784 * (k + 1)]
        mid = 0
        for (a, b), layer in zip(meta["input_slices"], layer1):
            x = sum(1 << i for i, v in enumerate(img[a:b]) if v >= 128)
            mid |= forward(layer, x)
        ref = forward(layer2, mid)
        sim = sum(1 << i for i, v in enumerate(line.split()) if v == "1")
        diff = bin(ref ^ sim).count("1")
        bad_spikes += diff
        bad_images += diff > 0
        score = [sum(ref >> p & 1 for p in range(c, n_out, meta["pooling_step"]))
                 for c in range(meta["num_classes"])]
        correct += score.index(max(score)) == labels[k]

    n = len(lines)
    print("%d anh x %d cong output" % (n, n_out))
    print("spike khac nhau giua Python va simulator: %d / %d (o %d anh)"
          % (bad_spikes, n * n_out, bad_images))
    print("do chinh xac tinh bang Python: %d / %d = %.2f%%"
          % (correct, n, 100.0 * correct / n))
    if bad_spikes:
        sys.exit("KHAC NHAU")


if __name__ == "__main__":
    main()
