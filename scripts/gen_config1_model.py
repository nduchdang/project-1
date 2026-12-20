"""Sinh model input.json co HINH DANG cua MNIST config 1 (RANC/TEA),
voi trong so tao ngau nhien co dinh (seed) -- KHONG phai model da huan luyen.

Dung de chay thu ca duong ong (anh MNIST -> packet -> 5 core -> output bus)
va do so phep toan / load / store; do chinh xac phan loai vo nghia.

Hinh dang (giong rancutils.teaconversion.create_cores):
  lop 1: core (j, 0), j = 0..3, 256 axon -> 64 neuron, neuron i cua core j
         gui toi core (0, 1) axon 64*j + i;
  lop 2: core (0, 1), 256 axon -> 250 neuron, neuron i gui toi output bus
         (0, 2) cong i;
  moi core: axons = [0, 1] * 128, weights = [1, -1, 1, -1],
  positive_threshold = 0, negative_threshold = 0, reset_mode = 0,
  reset_potential = 0, current_potential = 0, destination_tick = 0,
  leak = bias (so nguyen nho), connections ngau nhien 0/1.

Cach dung: python scripts/gen_config1_model.py <seed> <file_ra>
"""
import json
import random
import sys


def make_core(rng, coords, n_neurons, dst_fn):
    conn = [[1 if rng.random() < 0.5 else 0 for _ in range(256)]
            for _ in range(n_neurons)]
    neurons = []
    for i in range(n_neurons):
        (dx, dy), axon = dst_fn(i)
        neurons.append({
            "current_potential": 0, "reset_potential": 0,
            "weights": [1, -1, 1, -1], "leak": rng.randint(-2, 2),
            "positive_threshold": 0, "negative_threshold": 0,
            "reset_mode": 0,
            "destination_core_offset": [dx, dy],
            "destination_axon": axon, "destination_tick": 0,
        })
    return {"coordinates": list(coords), "axons": [0, 1] * 128,
            "connections": conn, "neurons": neurons}


def main():
    rng = random.Random(int(sys.argv[1]))
    cores = []
    for j in range(4):
        cores.append(make_core(rng, (j, 0), 64,
                               lambda i, j=j: ((-j, 1), 64 * j + i)))
    cores.append(make_core(rng, (0, 1), 250, lambda i: ((0, 1), i)))
    model = {"packets": [],
             "output_bus": {"coordinates": [0, 2], "num_outputs": 250},
             "cores": cores}
    with open(sys.argv[2], "w", newline="\n") as f:
        json.dump(model, f, separators=(",", ":"))
        f.write("\n")


if __name__ == "__main__":
    main()
