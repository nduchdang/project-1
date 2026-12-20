# Output chuẩn (golden)

Các file `<ten>.out.txt` là output của **simulator RANC gốc** (C++,
<https://github.com/UA-RCL/RANC>, thư mục `simulator/`, bản trên nhánh mặc
định ngày 2026-12-20), build bằng g++ 14 (MinGW) và chạy với
`simulator/config.json` gốc (trùng `configs/default.json`):

```sh
ranc_sim_goc -i fixtures/<ten>.json -o <ten>.out.txt -c config.json --ticks <n>
```

File gốc có BOM UTF-8 (3 byte `EF BB BF`) ở đầu do thư viện log plog ghi ra;
BOM đã được bỏ, phần còn lại giữ nguyên từng byte.

| Input | Số tick | Ghi chú |
| --- | --- | --- |
| `fixtures/two_core.json` | 16 | 2 core, có leak, reset tuyến tính, delay 2 |
| `fixtures/rand_s1.json` | 30 | `python scripts/gen_fixture.py 1 ...` |
| `fixtures/rand_s2.json` | 30 | seed 2 |
| `fixtures/rand_s3.json` | 30 | seed 3 |

Các model `rand_s*` có 4 core × 16 neuron × 16 axon, đích ngẫu nhiên (cả
output bus), delay 0..3, packet đầu vào trong 12 tick; có cả spike trùng và
packet rơi vào word đang xử lý (bản gốc in WARNING, bản này bỏ qua giống hệt).

Ngoài ra đã đối chiếu (không lưu vào repo) hai input có sẵn trong repo gốc:
`simulator/data/example/input.json` (10 tick) và
`simulator/data/vmm/josh-input.json` (16 tick): đều khớp từng byte.

`tests/test_sim.c` và `tests/test_cli.sh` so output của `ranc_sim` với các
file này.
