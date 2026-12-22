"""Sinh model input.json nho, ngau nhien nhung co dinh (seed), de doi chieu
simulator nay voi simulator RANC goc.

Cach dung: python scripts/gen_fixture.py <seed> <file_ra>
Luoi 4 x 3 (config mac dinh), output bus o (3,2) voi 8 cong.
4 core dung 16 axon x 16 neuron; gia tri nho de V luon vua 9 bit.
"""
import json
import random
import sys

CORES = [(0, 0), (1, 0), (2, 1), (0, 2)]
BUS = (3, 2)
NUM_OUT = 8
A_USED = 16
N_USED = 16
W = 4


def neuron(rng, here):
    # dich: core khac (hoac chinh no) hay output bus
    if rng.random() < 0.3:
        dst = BUS
        axon = rng.randrange(NUM_OUT)
    else:
        dst = rng.choice(CORES)
        axon = rng.randrange(A_USED)
    return {
        "current_potential": rng.randint(-5, 5),
        "reset_potential": rng.randint(-3, 3),
        "weights": [rng.randint(-3, 3) for _ in range(W)],
        "leak": rng.randint(-1, 1),
        "positive_threshold": rng.randint(2, 12),
        "negative_threshold": rng.randint(-12, -2),
        "reset_mode": rng.randint(0, 1),
        "destination_core_offset": [dst[0] - here[0], dst[1] - here[1]],
        "destination_axon": axon,
        "destination_tick": rng.randint(0, 3),
    }


def main():
    seed = int(sys.argv[1])
    out = sys.argv[2]
    rng = random.Random(seed)
    cores = []
    for here in CORES:
        cores.append({
            "coordinates": list(here),
            "axons": [rng.randrange(W) for _ in range(A_USED)],
            "connections": [[1 if rng.random() < 0.35 else 0
                             for _ in range(A_USED)] for _ in range(N_USED)],
            "neurons": [neuron(rng, here) for _ in range(N_USED)],
        })
    packets = []
    for _ in range(12):
        tick = []
        for _ in range(rng.randint(0, 10)):
            c = rng.choice(CORES[:2])
            tick.append({"destination_core": list(c),
                         "destination_axon": rng.randrange(A_USED),
                         "destination_tick": rng.randint(0, 2)})
        packets.append(tick)
    model = {"packets": packets,
             "output_bus": {"coordinates": list(BUS), "num_outputs": NUM_OUT},
             "cores": cores}
    with open(out, "w", newline="\n") as f:
        json.dump(model, f, indent=1)
        f.write("\n")


if __name__ == "__main__":
    main()
