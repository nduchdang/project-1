# Kết quả quét tham số (T35/T36)

Sinh bằng `python scripts/sweep.py` (sau `make`), khoảng 8 phút trên Windows.
Mỗi dòng của `benchmark.csv` là một lần chạy `ranc_sim --bench`; ý nghĩa các
cột xem README chính, mục "Profiler". Đồ thị SVG nằm trong `plots/` (mở bằng
trình duyệt, rê chuột lên điểm để xem số).

Workload:

- nhóm `axons`, `neurons`, `bits`, `sram`: `fixtures/rand_s1.json` (4 core × 16
  neuron dùng thật, 20 tick). Lưới mặc định 4 × 3, ô (3,2) là output bus nên
  có 11 core chạy.
- nhóm `strategy`: 10 ảnh đầu của tập test MNIST qua model hình dạng config 1
  (`scripts/gen_config1_model.py 1`, trọng số tổng hợp, không phải model đã
  huấn luyện), 12 tick.

## Nhận xét chính

| Thí nghiệm | Kết quả | Giải thích |
| --- | --- | --- |
| A = 64 → 1024 (`axons.svg`) | bit AND tăng đúng ×16 (3,6M → 57,7M); bit load/store tăng ×6,5 (9,8M → 64,3M); số lần đọc SRAM không đổi (56 320) | mỗi dòng CSRAM dài thêm A bit; AND rộng A bit mỗi neuron |
| N = 64 → 1024 (`neurons.svg`) | mọi số đếm của core tăng tuyến tính theo N (SRAM_READ 14 080 → 225 280) | `row_scan = all` quét cả N dòng, kể cả dòng không dùng |
| bits = 9 → 16 (`bits.svg`) | dòng CSRAM 368 → 445 bit; load/store +21%; packet 30 → 44 bit | 7 trường số + dx, dy tăng theo bits; AND không đổi |
| SRAM 4 → 64 KB (`sram.svg`) | `all`: bit đọc SRAM tăng theo số dòng (7,3M → 115M); `used`: giữ 471k | model chỉ dùng 16 dòng/core; `used` bỏ qua dòng trống |
| chiến lược (`strategy_mem.svg`, `strategy_ops.svg`) | load + store: 24,9M (gốc) → 12,8M (`potential`) → 4,5M (`used`) → 2,4M (`used` + `potential`) | `potential` chỉ ghi 9 bit thay vì 368; `used` bỏ 7 core rỗng và dòng trống |

- `row_scan` và `writeback` **không đổi output** (cùng hash `output.txt`).
- `skip_idle_cores = 1` **đổi output** với model kiểu TEA: neuron có leak ≥ 0
  và ngưỡng 0 tự bắn kể cả khi không có spike vào, nên bỏ qua core rỗng làm
  mất các spike đó. Chiến lược này chỉ đúng khi neuron không tự bắn được.
- `axon_scan = active` không đổi output; mức tiết kiệm phụ thuộc kích thước tile,
  xem thí nghiệm E2 bên dưới.

# Thí nghiệm E1/E2: compute unit và tile (T34)

Sinh bằng `python scripts/sweep_arch.py`; số liệu và đồ thị ở `arch/`. Workload:
model MNIST đã huấn luyện, 100 ảnh đầu của tập test, 102 tick,
`row_scan = used`. Mọi cấu hình cho `output.txt` giống cấu hình gốc từng byte
(97/100 ảnh đúng). Chu kỳ là mô hình mô tả ở README chính, không phải số đo RTL.

**E1, tile 32 × 32, `axon_scan = all`** (`arch/compute_sweep.csv`, `cu_speedup.svg`)

| P | chu kỳ / tick | nhanh hơn P = 1 |
| ---: | ---: | ---: |
| 1 | 66 252 | 1,00 |
| 2 | 34 252 | 1,93 |
| 4 | 18 380 | 3,60 |
| 8 | 10 444 | 6,34 |
| 16 | 6 348 | 10,44 |
| 32 | 4 300 | 15,41 |

- Số lần gọi, số phép toán và bit SRAM không đổi theo P; chỉ chu kỳ đổi.
- Tốc độ tăng chậm dần vì load và store không song song: với core 250 neuron,
  2 000 chu kỳ đọc + 250 chu kỳ ghi + 2 chu kỳ điều khiển là phần cố định.
- P lớn hơn `tile_neurons` không có thêm lợi ích: mỗi tile chỉ có chừng đó neuron
  để chia cho các compute unit.

**E2, P = 4** (`arch/tile_sweep.csv`, `tile_calls.svg`, `tile_bits.svg`, `tile_cycles.svg`)

| Tile | load = compute (all) | store | chu kỳ / tick (all) | KB đọc (all) | KB đọc (active) | chu kỳ / tick (active) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 8 × 8 | 208 896 | 6 528 | 24 380 | 2 319 | 1 786 | 17 189 |
| 16 × 16 | 52 224 | 3 264 | 20 380 | 2 319 | 1 962 | 13 253 |
| 32 × 32 | 13 056 | 1 632 | 18 380 | 2 319 | 2 118 | 11 271 |
| 64 × 64 | 3 264 | 816 | 17 380 | 2 319 | 2 147 | 10 279 |
| 128 × 128 | 1 224 | 612 | 16 880 | 2 319 | 2 204 | 9 782 |
| 256 × 256 | 510 | 510 | 16 630 | 2 319 | 2 295 | 9 534 |

- `all`: tổng KB đọc không đổi; tile nhỏ chia cùng lượng dữ liệu thành nhiều lần
  gọi hơn, nên tốn thêm chu kỳ đọc.
- `active`: tile nhỏ dễ rơi vào vùng ảnh trống nên bỏ qua được nhiều hơn (8 × 8
  đọc ít hơn 23%, 256 × 256 chỉ ít hơn 1%), đổi lại nhiều lần gọi và chu kỳ hơn.
- Bộ đệm cho một tile cần khoảng `tile_neurons × (tile_axons + 112)` bit (112 bit
  là phần tham số của dòng): 576 byte với 32 × 32, 11 776 byte với 256 × 256, tức
  bằng cả CSRAM của core.
