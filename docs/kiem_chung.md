# Kiểm chứng simulator (T32/T39)

## 1. Đối chiếu với simulator RANC gốc

Simulator C++ gốc (<https://github.com/UA-RCL/RANC>, `simulator/`) được build
riêng ở thư mục tạm (không đưa vào repo) và chạy cùng input với `ranc_sim`.
So `output.txt` từng byte (bỏ BOM UTF-8 ở đầu file gốc):

| Input | Tick | Kết quả |
| --- | --- | --- |
| `simulator/data/example/input.json` (repo gốc) | 10 | giống hệt |
| `simulator/data/vmm/josh-input.json` (repo gốc) | 16 | giống hệt |
| `fixtures/two_core.json` | 16 | giống hệt |
| `fixtures/rand_s1.json`, `rand_s2.json`, `rand_s3.json` | 30 | giống hệt (gồm cả spike trùng và packet rơi vào word đang xử lý) |
| model config 1 tổng hợp + 3 ảnh MNIST đầu (`--mnist`) | 5 | giống hệt |

Hai input khác của repo gốc (`data/test.json`, `data/mceliece/mceliece-1.json`)
sai định dạng: bản gốc báo lỗi hoặc dừng đột ngột, `ranc_sim` từ chối khi nạp.

Output của 4 file trong `fixtures/` được lưu ở `fixtures/golden/` và được
`tests/test_sim.c`, `tests/test_cli.sh` kiểm tra mỗi lần `make test`.

## 2. Công thức đếm (tự kiểm)

Với `row_scan = all`, `axon_scan = all`, `writeback = full_row`, mỗi tick và
mỗi core chạy (C core, R dòng quét, A axon, `row_bits` bit mỗi dòng):

| Sự kiện | count | bits |
| --- | --- | --- |
| `SRAM_READ` | R | R × row_bits |
| `SRAM_WRITE` | R (`potential`: R) | R × row_bits (`potential`: R × bits) |
| `OP_AND` | R | R × A |
| `OP_ADD` | Σ số axon tích cực + R (leak) | count × bits |
| `SCHED_READ`, `SCHED_CLEAR` | 1 | A |
| `SCHED_WRITE` | số spike được ghi | 1 mỗi spike |
| `PKT_SEND` = `PKT_DELIVER` | số neuron bắn + packet đầu vào | 30 mỗi packet |
| `PKT_HOP` | Σ (\|dx\| + \|dy\|) | 30 mỗi hop |

`tests/test_sim.c` (`test_count_formula`) kiểm tra
`SRAM_READ = ticks × C × R` và `bits(OP_AND) = ticks × C × R × A` trên model
thật; số liệu trong `results/benchmark.csv` cũng khớp (ví dụ 20 tick × 11 core
× 256 dòng = 56 320 lần đọc SRAM).

`tests/test_bench.c` kiểm tra tổng `events.csv` = `summary.csv` cho cả 10 sự
kiện.

`tests/test_metrics.c` lặp lại toàn bộ bảng công thức trên **10 cấu hình**
(mặc định; A = 64 và 1024; N = 64 và 700; bits = 14; `writeback = potential`;
`row_scan = used`; kết hợp used + potential + bits 12; T = 32). Với mỗi cấu
hình: mọi dòng của bảng đều khớp, và tổng `events.csv` = tổng profiler cho cả
10 sự kiện.

### Số hop của mạng hình dạng config 1 (tính tay)

`test_config1_hops_by_hand` dựng tay mạng 4 core lớp 1 `(j,0)` → core lớp 2
`(0,1)` → output bus `(0,2)`, mỗi spike vào làm đúng một neuron mỗi lớp bắn.
Bơm k = (3, 1, 4, 2) spike vào core j = 0..3. Mỗi spike vào core j đi:

| Chặng | Số hop |
| --- | --- |
| router (0,0) → core (j,0) (packet đầu vào) | j |
| core (j,0) → core (0,1) | j + 1 |
| core (0,1) → output bus (0,2) | 1 |

Tổng hop = Σ k_j (2j + 2) = 3·2 + 1·4 + 4·6 + 2·8 = 50; PKT_SEND = PKT_DELIVER
= 10 + 10 + 10 = 30; SCHED_WRITE = 20 (10 vào lớp 1, 10 vào lớp 2); output
bus nhận 10. Simulator cho đúng các số này.

## 3. Giới hạn đã biết

- NoC giao packet ngay trong tick (giống bản gốc); không mô phỏng trễ hay tắc
  nghẽn, chỉ đếm số hop.
- Packet đầu vào được bơm qua router của core (0,0) như bản gốc, nên cũng
  được tính vào `PKT_SEND/HOP/DELIVER`.
- Chu kỳ mô phỏng (T34) là mô hình, không phải số đo trên RTL.
- `skip_idle_cores = 1` có thể đổi output (xem `results/README.md`).
- Model tổng hợp (`gen_config1_model.py`) chỉ dùng để đo số đếm. Độ chính xác
  thật đo bằng model đã huấn luyện `mnist_output/mnist_config_1.json`.

## 4. Đối chiếu với mô hình Python (T09/T33)

`scripts/ref_model.py` tính lại mạng config 1 từ file model bằng Python thuần
(không dùng simulator), rồi so với `output.txt` ở từng cổng output:

| Phép so | Kết quả |
| --- | --- |
| Spike output, 10.000 ảnh × 250 cổng | 0 / 2.500.000 khác nhau |
| Độ chính xác tính bằng Python | 9.219 / 10.000 = 92,19% |
| Cấu hình tile 32 × 32, P = 8, `used`, `active`, `potential` trên 10.000 ảnh | `output.txt` giống cấu hình gốc từng byte |

Phép so này kiểm tra simulator tính đúng mạng đã xuất ra file; nó không chạy
lại TensorFlow.

## 5. Chu kỳ và tile (T34)

`tests/test_tile_engine.c` kiểm tra:

- cấu hình mặc định ra 66 050 chu kỳ mỗi tick, bằng công thức 2.4 của luận văn;
- core 4 axon × 2 neuron với tile 2 × 2: số lần gọi, số bit, chu kỳ và điện thế
  khớp số tính tay, với P = 1, 2, 4;
- 100 tổ hợp tile × P × `axon_scan` × `writeback` trên 3 model ngẫu nhiên: output
  giống file golden của RANC gốc; với `axon_scan = all`, tổng bit đọc và bit AND
  không đổi theo tile.
