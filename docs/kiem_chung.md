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

## 3. Giới hạn đã biết

- NoC giao packet ngay trong tick (giống bản gốc); không mô phỏng trễ hay tắc
  nghẽn, chỉ đếm số hop.
- Packet đầu vào được bơm qua router của core (0,0) như bản gốc, nên cũng
  được tính vào `PKT_SEND/HOP/DELIVER`.
- `axon_scan = active` chưa được `neuron_block_run` (A) dùng.
- `skip_idle_cores = 1` có thể đổi output (xem `results/README.md`).
- Model MNIST trong repo là model tổng hợp; đo độ chính xác cần model TEA đã
  huấn luyện (phần của A) và bước pooling/dự đoán lớp (T23, A).
