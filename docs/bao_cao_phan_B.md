# Phần B: Simulator, bộ đếm và kết quả đo

Tài liệu này là phần kết quả đo của thành viên B cho báo cáo đồ án: cách
simulator đếm load / store / compute, các thí nghiệm thay đổi kích thước và
chiến lược, kết quả và nhận xét. Cách kiểm chứng độ đúng của simulator ở
`docs/kiem_chung.md`.

## 1. Simulator và bộ đếm

Simulator viết lại kiến trúc RANC bằng C11 (`src/`). Mỗi tick, mỗi core:

1. đọc word hiện tại của scheduler (spike của A axon);
2. với mỗi dòng CSRAM được quét: đọc dòng, AND kết nối với spike, cộng
   weight theo loại axon, cộng leak, so ngưỡng, nếu bắn thì gửi packet qua
   NoC (định tuyến X trước, Y sau), ghi lại dòng;
3. xóa word vừa xử lý.

Output của simulator **giống từng byte** với simulator C++ gốc trên 7 input
(gồm 3 ảnh MNIST qua mạng config 1), xem `docs/kiem_chung.md`.

Mọi truy cập bộ nhớ và phép toán được đếm theo (core, sự kiện), đơn vị bit:

| Nhóm | Sự kiện | Mỗi lần | Bit mỗi lần (mặc định) |
| --- | --- | --- | --- |
| load | `SRAM_READ` | đọc 1 dòng CSRAM | row_bits = 368 |
| load | `SCHED_READ` | đọc word scheduler | A = 256 |
| store | `SRAM_WRITE` | ghi lại dòng (`full_row`) / chỉ V (`potential`) | 368 / bits = 9 |
| store | `SCHED_WRITE` | đặt 1 bit spike | 1 |
| store | `SCHED_CLEAR` | xóa word | A = 256 |
| compute | `OP_AND` | AND kết nối × spike, 1 lần/neuron | A = 256 |
| compute | `OP_ADD` | cộng weight (mỗi axon tích cực) + leak | bits = 9 |
| comm | `PKT_SEND`, `PKT_HOP`, `PKT_DELIVER` | gửi / mỗi hop / nhận packet | 2·bits + log2 A + log2 T = 30 |

Độ dài một dòng CSRAM: `row_bits = A + bits·(5 + W) + 1 + 2·bits + log2 A + log2 T`.

Kết quả ghi ra `summary.csv` (tổng), `per_core.csv` (theo core),
`events.csv` (từng lần đếm), và một dòng trong `benchmark.csv` mỗi lần chạy
(`--bench`).

## 2. Phân bố chi phí ở cấu hình gốc

Workload: 10 ảnh đầu của tập test MNIST qua mạng hình dạng config 1
(4 core 256 → 64, 1 core 256 → 250, output bus 250 cổng; trọng số tổng hợp),
12 tick, lưới 4 × 3 (11 core chạy), cấu hình gốc (`row_scan = all`,
`writeback = full_row`).

| Sự kiện | Số lần | KB |
| --- | ---: | ---: |
| SRAM_READ | 33 792 | 1 518,0 |
| SRAM_WRITE | 33 792 | 1 518,0 |
| SCHED_READ | 132 | 4,1 |
| SCHED_WRITE | 3 100 | 0,4 |
| SCHED_CLEAR | 132 | 4,1 |
| OP_AND | 33 792 | 1 056,0 |
| OP_ADD | 275 778 | 303,0 |
| PKT_SEND | 4 883 | 17,9 |
| PKT_HOP | 8 311 | 30,4 |
| PKT_DELIVER | 4 883 | 17,9 |

Theo bit: load 34,1%, store 34,1%, compute 30,4%, truyền thông 1,5%.
Trung bình mỗi ảnh đọc khoảng 155 KB CSRAM.

Nhận xét:

- **Bộ nhớ CSRAM chiếm phần lớn chi phí.** Cấu hình gốc đọc rồi ghi lại cả
  dòng 368 bit cho mọi neuron ở mọi core mỗi tick, kể cả 7 core không có
  neuron nào và các dòng không dùng (core lớp 1 chỉ dùng 64/256 dòng).
- Số phép AND bằng đúng số lần đọc dòng (mỗi neuron 1 phép AND rộng A bit);
  số phép cộng phụ thuộc số spike (axon tích cực) nên thay đổi theo ảnh.
- Truyền thông trên NoC nhỏ (1,5%) vì packet chỉ 30 bit và mạng thưa.

## 3. Thay đổi kích thước

Workload: model ngẫu nhiên có seed `fixtures/rand_s1.json` (4 core × 16
neuron × 16 axon dùng thật), 20 tick, lưới 4 × 3, SRAM vừa đủ N dòng. Mỗi lần
chỉ đổi một tham số (`--set`), output không đổi giữa các lần chạy.

### 3.1. Số axon A (`results/plots/axons.svg`)

![Load/store/compute theo A](../results/plots/axons.svg)

| A | row_bits | SRAM_READ | bit AND | bit load | bit store |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 64 | 174 | 56 320 | 3,6M | 9,8M | 9,8M |
| 128 | 239 | 56 320 | 7,2M | 13,5M | 13,5M |
| 256 | 368 | 56 320 | 14,4M | 20,8M | 20,8M |
| 512 | 625 | 56 320 | 28,8M | 35,3M | 35,3M |
| 1024 | 1138 | 56 320 | 57,7M | 64,3M | 64,3M |

Số lần đọc không đổi (= 20 tick × 11 core × 256 dòng); bit AND tăng đúng
tỉ lệ A; bit load/store tăng theo row_bits (phần A trong dòng lớn dần nên
gần tuyến tính khi A lớn).

### 3.2. Số neuron N (`results/plots/neurons.svg`)

![Load/store/compute theo N](../results/plots/neurons.svg)

| N | SRAM_READ | bit load | phép toán (AND + ADD) |
| ---: | ---: | ---: | ---: |
| 64 | 14 080 | 5,2M | 28 923 |
| 256 | 56 320 | 20,8M | 113 403 |
| 1024 | 225 280 | 83,0M | 451 323 |

Mọi chi phí của core tăng tuyến tính theo N vì `row_scan = all` quét cả
N dòng; truyền thông không đổi (số spike không đổi).

### 3.3. Độ rộng bit (`results/plots/bits.svg`)

![Load/store/compute theo bits](../results/plots/bits.svg)

bits 9 → 16: dòng CSRAM 368 → 445 bit (+21%), load/store +21%, packet
30 → 44 bit; số phép toán và bit AND không đổi.

### 3.4. Dung lượng SRAM (`results/plots/sram.svg`)

![Bit đọc SRAM theo dung lượng](../results/plots/sram.svg)

Cho N = số dòng vừa SRAM (4 KB → 89 dòng, 8 KB → 178, 16 KB → 356, 64 KB →
1424). Với `row_scan = all`, bit đọc SRAM tăng theo dung lượng (7,3M → 115M)
dù model chỉ dùng 16 dòng/core; với `row_scan = used` giữ 471k ở mọi dung
lượng. SRAM lớn chỉ có lợi khi model cần nhiều neuron; nếu quét cả SRAM thì
chi phí tăng theo dung lượng chứ không theo model.

## 4. Thay đổi chiến lược

Workload như mục 2 (10 ảnh MNIST, config 1).

![Lưu lượng bộ nhớ theo chiến lược](../results/plots/strategy_mem.svg)

![Số phép toán theo chiến lược](../results/plots/strategy_ops.svg)

| row_scan | writeback | bỏ qua core rỗng | load + store (KB) | so với gốc | phép toán | output |
| --- | --- | --- | ---: | ---: | ---: | --- |
| all | full_row | không | 3 044,6 | 100% | 309 570 | gốc |
| all | potential | không | 1 563,8 | 51,4% | 309 570 | giống |
| used | full_row | không | 554,2 | 18,2% | 254 130 | giống |
| used | potential | không | 288,1 | 9,5% | 254 130 | giống |
| all | full_row | có | 1 153,5 | 37,9% | 248 400 | **khác** |
| used | potential | có | 236,3 | 7,8% | 232 920 | **khác** |

- `writeback = potential` chỉ ghi lại trường V (9 bit thay vì 368) vì chỉ V
  thay đổi sau mỗi tick: giảm gần một nửa lưu lượng, không đổi kết quả.
- `row_scan = used` chỉ quét dòng có neuron: bỏ 7 core rỗng và 192 dòng
  thừa của mỗi core lớp 1, giảm 82% lưu lượng và 18% phép toán, không đổi
  kết quả.
- Kết hợp hai chiến lược: còn 9,5% lưu lượng bộ nhớ, output giữ nguyên.
- `skip_idle_cores` (bỏ qua core không có spike) **làm đổi output** với
  model kiểu TEA: neuron có leak ≥ 0 và ngưỡng 0 bắn cả khi không có spike vào.
  Chiến lược này chỉ dùng được khi neuron không tự bắn.

## 5. Giới hạn

- NoC giao packet ngay trong tick (giống bản gốc), chỉ đếm hop, không mô
  phỏng trễ hay tắc nghẽn.
- `axon_scan = active` được đo cùng thí nghiệm tile, xem `results/README.md`.
- Model MNIST là model tổng hợp; số đếm phụ thuộc kích thước và số spike nên
  đủ để so sánh chiến lược, nhưng độ chính xác (12,5% trên 200 ảnh) không có
  ý nghĩa. Cần model TEA đã huấn luyện để báo cáo độ chính xác.
- Số đếm là số sự kiện ở mức kiến trúc (bit đọc/ghi, phép toán), không phải
  năng lượng hay thời gian; muốn ra năng lượng cần nhân với chi phí mỗi bit
  của công nghệ cụ thể.

## 6. Tái tạo

```sh
make && make test
python scripts/sweep.py          # results/benchmark.csv + results/plots/*.svg
python scripts/demo.py           # chạy baseline + 1 thí nghiệm, lưu vào results/demo/
```
