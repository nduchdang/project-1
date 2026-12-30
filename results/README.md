# Kết quả quét tham số (T35/T36)

Sinh bằng `python scripts/sweep.py` (sau `make`, cần `data/mnist`). Mỗi dòng của
`benchmark.csv` là một lần chạy `ranc_sim --bench`; ý nghĩa các cột xem README
chính, mục "Profiler". Đồ thị SVG nằm trong `plots/` (mở bằng trình duyệt, rê
chuột lên điểm để xem số).

Workload:

- nhóm `axons`, `neurons`: model ngẫu nhiên `fixtures/rand_s1.json` (4 core × 16
  neuron dùng thật, 20 tick). Model đã huấn luyện cần đủ 256 axon và 250 neuron
  mỗi core nên không chạy được với 64 hay 128.
- các nhóm còn lại: model MNIST đã huấn luyện, 100 ảnh đầu của tập test, 102 tick.

Lưới 4 × 3, một ô là output bus nên có 11 core chạy. Model đã huấn luyện chỉ dùng
5 core trong số đó.

## Nhận xét chính

| Thí nghiệm | Kết quả | Giải thích |
| --- | --- | --- |
| Cấu hình gốc (`baseline_share.svg`) | load 34,1%, store 34,1%, compute 30,6%, packet 1,3% số bit | mỗi tick đọc rồi ghi lại cả dòng 368 bit của mọi neuron |
| A = 64 → 1024 (`axons.svg`) | bit AND tăng đúng 16 lần; bit load/store tăng 6,5 lần; số lần đọc SRAM không đổi | mỗi dòng CSRAM dài thêm A bit; AND rộng A bit mỗi neuron |
| N = 64 → 1024 (`neurons.svg`) | số lần đọc SRAM tăng 16 lần (14 080 → 225 280) | `row_scan = all` quét cả N dòng, kể cả dòng không dùng |
| bits = 9 → 16 (`bits.svg`) | dòng CSRAM 368 → 445 bit; load/store +21%; packet 30 → 44 bit | 9 trường số + dx, dy tăng theo bits; AND không đổi |
| SRAM, giữ N = 256 (`sram_fit.csv`) | 4 và 8 KB không nạp được model; 11,5, 16 và 64 KB cùng đúng 97/100 | cần 250 dòng × 46 byte = 11 500 byte |
| SRAM, N = số dòng vừa SRAM (`sram.svg`) | quét mọi dòng: 106M → 588M bit đọc; chỉ dòng có neuron: giữ 19M | chi phí tăng vì quét nhiều dòng trống hơn, không phải vì SRAM lớn hơn |
| Chiến lược (`strategy_*.svg`) | đọc + ghi SRAM: 211,4M (gốc) → 108,3M (`potential`) → 38,0M (`used`) → 19,5M (cả hai, giảm 10,9 lần); chu kỳ chỉ giảm 2% | `potential` chỉ ghi 9 bit thay vì 368; `used` bỏ 6 core rỗng và dòng trống; thời gian chủ yếu do compute ở core lớn nhất |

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

**E2, P = 1** (`arch/tile_sweep.csv`, `tile_calls.svg`, `tile_bits.svg`, `tile_cycles.svg`)

| Tile | load = compute (all) | store | chu kỳ / tick (all) | KB đọc (all) | KB đọc (active) | chu kỳ / tick (active) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 8 × 8 | 208 896 | 6 528 | 72 252 | 2 319 | 1 786 | 44 010 |
| 16 × 16 | 52 224 | 3 264 | 68 252 | 2 319 | 1 962 | 40 074 |
| 32 × 32 | 13 056 | 1 632 | 66 252 | 2 319 | 2 118 | 38 092 |
| 64 × 64 | 3 264 | 816 | 65 252 | 2 319 | 2 147 | 37 099 |
| 128 × 128 | 1 224 | 612 | 64 752 | 2 319 | 2 204 | 36 603 |
| 256 × 256 | 510 | 510 | 64 502 | 2 319 | 2 295 | 36 355 |

- `all`: tổng KB đọc không đổi; tile nhỏ chia cùng lượng dữ liệu thành nhiều lần
  gọi hơn, nên tốn thêm chu kỳ đọc.
- `active`: tile nhỏ dễ rơi vào vùng ảnh trống nên bỏ qua được nhiều hơn (8 × 8
  đọc ít hơn 23%, 256 × 256 chỉ ít hơn 1%), đổi lại nhiều lần gọi và chu kỳ hơn.
- Bộ đệm cho một tile cần khoảng `tile_neurons × (tile_axons + 112)` bit (112 bit
  là phần tham số của dòng): 576 byte với 32 × 32, 11 776 byte với 256 × 256, tức
  bằng cả CSRAM của core.

# Kết hợp các thay đổi

Sinh bằng `python scripts/sweep_combo.py`; số liệu và đồ thị ở `combo/`. Mọi cấu
hình cho output giống cấu hình gốc từng byte (script dừng nếu khác).

**Thêm từng thay đổi một, 100 ảnh** (`steps.csv`, `steps_sram.svg`, `steps_cycles.svg`)

| Cấu hình | Chu kỳ | Bit SRAM đọc + ghi |
| --- | ---: | ---: |
| Gốc | 6 737 100 | 211 402 752 |
| + `row_scan = used` | 6 579 204 | 37 986 432 |
| + `writeback = potential` | 6 579 204 | 19 457 724 |
| + tile 32 × 32 | 6 757 704 | 19 457 724 |
| + `axon_scan = active` | 3 885 404 | 17 814 716 |
| + 8 compute unit | 696 166 | 17 814 716 |

Lưu lượng SRAM giảm nhờ `used` và `potential`; chu kỳ giảm chủ yếu nhờ 8 compute
unit (5,6 lần), tức là nhờ thêm phần cứng.

**Quét chéo, 100 ảnh** (`cross.csv`, `pareto.svg`): 264 cấu hình (`row_scan` ×
`writeback` × `axon_scan` × tile × compute unit) và cấu hình gốc. Đường Pareto:

| Tile | Compute unit | Chu kỳ | Bit SRAM |
| --- | ---: | ---: | ---: |
| 256 × 256 | 32 | 168 164 | 19 262 652 |
| 128 × 128 | 32 | 193 414 | 18 517 180 |
| 64 × 64 | 32 | 243 914 | 18 054 332 |
| 32 × 32 | 32 | 345 064 | 17 814 716 |
| 16 × 16 | 16 | 664 226 | 16 536 764 |
| 8 × 8 | 8 | 1 299 736 | 15 091 916 |

Cả sáu điểm đều dùng `used`, `potential`, `active`. Hai trục này chưa tính chi phí
phần cứng nên nhiều compute unit hơn luôn có lợi. Cấu hình cuối là cấu hình nhanh
nhất trong ngân sách **tối đa 8 compute unit và 1 KB bộ đệm tile mỗi core**: tile
32 × 32 (bộ đệm 576 byte), 8 compute unit. Ngân sách này là giả định của nhóm, đổi
ở `MAX_CU` và `MAX_BUF` trong script.

**Cấu hình cuối, 10.000 ảnh** (`final.csv`)

| Chỉ số | Gốc | Kết hợp | Giảm |
| --- | ---: | ---: | ---: |
| Chu kỳ | 660 632 100 | 67 911 676 | 9,7 lần |
| Bit SRAM đọc + ghi | 20 729 905 152 | 1 759 988 148 | 11,8 lần |
| Số ảnh đúng | 9 219 | 9 219 | output giống từng byte |
