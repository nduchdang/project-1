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

Workload: 100 ảnh đầu của tập test MNIST qua model config 1 đã huấn luyện
(4 core 256 → 64, 1 core 256 → 250, output bus 250 cổng), 102 tick, lưới 4 × 3
(11 core chạy), cấu hình gốc (`row_scan = all`, `writeback = full_row`).

| Sự kiện | Số lần | KB |
| --- | ---: | ---: |
| SRAM_READ | 287 232 | 12 903,0 |
| SRAM_WRITE | 287 232 | 12 903,0 |
| SCHED_READ | 1 122 | 35,1 |
| SCHED_WRITE | 28 785 | 3,5 |
| SCHED_CLEAR | 1 122 | 35,1 |
| OP_AND | 287 232 | 8 976,0 |
| OP_ADD | 2 396 838 | 2 633,2 |
| PKT_SEND | 35 540 | 130,2 |
| PKT_HOP | 65 960 | 241,6 |
| PKT_DELIVER | 35 540 | 130,2 |

Theo bit: load 34,1%, store 34,1%, compute 30,6%, truyền thông 1,3%
(`results/plots/baseline_share.svg`). Trung bình mỗi ảnh đọc khoảng 129 KB CSRAM.

Nhận xét:

- **Bộ nhớ CSRAM chiếm phần lớn chi phí.** Cấu hình gốc đọc rồi ghi lại cả
  dòng 368 bit cho mọi neuron ở mọi core mỗi tick, kể cả 6 core không có
  neuron nào và các dòng không dùng (core lớp 1 chỉ dùng 64/256 dòng).
- Số phép AND bằng đúng số lần đọc dòng (mỗi neuron 1 phép AND rộng A bit);
  số phép cộng phụ thuộc số spike (axon tích cực) nên thay đổi theo ảnh.
- Truyền thông trên NoC nhỏ (1,3%) vì packet chỉ 30 bit và mạng thưa.

## 3. Thay đổi kích thước

Workload của 3.1 và 3.2: model ngẫu nhiên có seed `fixtures/rand_s1.json` (4 core × 16
neuron × 16 axon dùng thật), 20 tick, lưới 4 × 3, SRAM vừa đủ N dòng. Mỗi lần
chỉ đổi một tham số (`--set`), output không đổi giữa các lần chạy. Model đã huấn
luyện cần đủ 256 axon và 250 neuron nên không dùng được ở đây. Mục 3.3 và 3.4 dùng
workload của mục 2.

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

**Có nạp được model không?** Giữ N = 256, chỉ đổi dung lượng
(`results/sram_fit.csv`): 4 KB (89 dòng) và 8 KB (178 dòng) không nạp được vì core
lớp 2 cần 250 dòng, tức 11 500 byte. 11,5 KB, 16 KB và 64 KB cùng đúng 97/100 ảnh.

**Quét cả SRAM tốn bao nhiêu?** Đồ thị cho N = số dòng vừa SRAM (11,5 KB → 256
dòng, 16 KB → 356, 32 KB → 712, 64 KB → 1424). Với `row_scan = all`, bit đọc SRAM
tăng từ 106M lên 588M; với `row_scan = used` giữ 19M ở mọi dung lượng. Chi phí tăng
theo số dòng bị quét, không phải theo dung lượng.

## 4. Thay đổi chiến lược

Workload như mục 2. Đồ thị bỏ các cấu hình làm đổi output.

![Lưu lượng bộ nhớ theo chiến lược](../results/plots/strategy_mem.svg)

![Số phép toán theo chiến lược](../results/plots/strategy_ops.svg)

| row_scan | writeback | bỏ qua core rỗng | load + store (KB) | so với gốc | phép toán | output |
| --- | --- | --- | ---: | ---: | ---: | --- |
| all | full_row | không | 25 879,6 | 100% | 2 684 070 | gốc |
| all | potential | không | 13 292,2 | 51,4% | 2 684 070 | giống |
| used | full_row | không | 4 710,7 | 18,2% | 2 212 830 | giống |
| used | potential | không | 2 448,8 | 9,5% | 2 212 830 | giống |
| all | full_row | có | 11 534,7 | 44,6% | 2 335 862 | **khác** |
| used | potential | có | 2 363,3 | 9,1% | 2 181 062 | **khác** |

- `writeback = potential` chỉ ghi lại trường V (9 bit thay vì 368) vì chỉ V
  thay đổi sau mỗi tick: giảm gần một nửa lưu lượng, không đổi kết quả.
- `row_scan = used` chỉ quét dòng có neuron: bỏ 6 core rỗng và 192 dòng
  thừa của mỗi core lớp 1, giảm 82% lưu lượng và 18% phép toán, không đổi
  kết quả.
- Kết hợp hai chiến lược: còn 9,5% lưu lượng bộ nhớ, output giữ nguyên. Tính riêng
  SRAM thì giảm 10,9 lần.
- Chu kỳ mô phỏng chỉ giảm 2% (`strategy_cycles.svg`), vì thời gian chủ yếu là
  compute ở core lớn nhất. Muốn nhanh hơn phải đổi tile và số compute unit.
- `skip_idle_cores` (bỏ qua core không có spike) **làm đổi output** với
  model kiểu TEA: neuron có leak ≥ 0 và ngưỡng 0 bắn cả khi không có spike vào.
  Chiến lược này chỉ dùng được khi neuron không tự bắn.

## 5. Giới hạn

- NoC giao packet ngay trong tick (giống bản gốc), chỉ đếm hop, không mô
  phỏng trễ hay tắc nghẽn.
- `axon_scan = active` được đo cùng thí nghiệm tile, xem `results/README.md`.
- Số đếm là số sự kiện ở mức kiến trúc (bit đọc/ghi, phép toán), không phải
  năng lượng hay thời gian; muốn ra năng lượng cần nhân với chi phí mỗi bit
  của công nghệ cụ thể.

## 6. Tái tạo

```sh
make && make test
python scripts/sweep.py          # results/benchmark.csv + results/plots/*.svg
python scripts/demo.py           # chạy baseline + 1 thí nghiệm, lưu vào results/demo/
```
