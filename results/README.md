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
- `axon_scan = active` chưa có tác dụng: `neuron_block_run` (phần của A) chưa
  đọc khóa này, nên số đếm giống `all`.
