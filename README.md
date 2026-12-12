# RANC simulator (C)

Đây là bản viết lại bằng C11 của simulator kiến trúc neuromorphic RANC
(bản gốc C++: <https://github.com/UA-RCL/RANC>, thư mục `simulator/src`).
Bản này có thêm bộ đếm load / compute / store, số phép toán, số bit/byte SRAM
và packet/hop. Mọi kích thước phần cứng và chiến lược đếm đều chỉnh được
bằng config.

Trạng thái hiện tại (T06): phần hạ tầng đã xong và có test, gồm config,
profiler, CSRAM, scheduler, lưới core và output bus. Các khối xử lý chính
vẫn là stub, trả `RANC_ERR_NOT_IMPLEMENTED` (xem `src/stubs.c`).

## Build và test

Cần `gcc` (C11) và GNU `make`.

```sh
make            # -> build/ranc_sim
make test       # chạy mọi tests/test_*.c; qua hết thì in "TAT CA TEST DEU QUA"
make clean

# kiểm tra bộ nhớ (cần gcc/clang có ASan/UBSan, ví dụ trên Linux)
make test CFLAGS="-std=c11 -O1 -g -fsanitize=address,undefined"
make test SAN=1                 # cách viết tắt của lệnh trên
```

- Cờ `-std=c11 -Wall -Wextra -Werror -pedantic` luôn được bật. Ghi đè `CFLAGS`
  từ dòng lệnh không làm mất các cờ này, cũng không làm mất đường dẫn include.
- Khi đổi `CFLAGS`, mọi thứ tự động được build lại.
- Với sanitizer, test dừng ngay ở lỗi đầu tiên (`halt_on_error=1`).
- gcc MinGW trên Windows không có ASan/UBSan. Muốn chạy kiểm tra bộ nhớ thì
  dùng Linux, WSL hoặc Docker, ví dụ image `gcc:14`.

Thư viện ngoài duy nhất là cJSON v1.7.18 (`third_party/cjson`, giấy phép MIT).

## Chạy

```sh
./build/ranc_sim [--config configs/default.json] [--set key=value ...] \
                 [--model input.json] [--ticks 16] [--out build/out]
```

Ví dụ:

```text
$ ./build/ranc_sim --set sram_capacity_bytes=4096
ranc_sim: cau hinh configs/default.json
  luoi core       : 4 x 3 (12 core)
  core            : 256 axon, 256 neuron, 4 trong so, 9 bit, T = 16
  dong CSRAM      : 368 bit (46.000 byte)
  dung luong SRAM : 4096 byte -> so dong SRAM = 89
  (chu y: SRAM chi chua 89 / 256 neuron)
  chien luoc      : row_scan=all axon_scan=all writeback=full_row skip_idle_cores=0
  mo phong        : 16 tick, ket qua -> build/out
model_json_load: bo qua (khong co --model, luoi rong)
sim_run: not implemented
```

Mã thoát:

| Mã | Ý nghĩa |
| --- | --- |
| 0 | thành công |
| 1 | lỗi cấu hình, khởi tạo hoặc mô phỏng |
| 2 | sai tham số dòng lệnh |
| 3 | chạy tới một hàm chưa cài đặt (`not implemented`) |

## Cấu hình (`configs/default.json`)

Config được áp theo thứ tự: giá trị mặc định → file JSON → từng `--set`.
Khóa lạ hoặc giá trị sai thì báo lỗi, và cấu hình giữ nguyên như trước.

| Khóa | Mặc định | Ý nghĩa |
| --- | --- | --- |
| `num_neurons` (N) | 256 | số neuron mỗi core |
| `num_axons` (A) | 256 | số axon mỗi core |
| `num_cores_x`, `num_cores_y` | 4, 3 | kích thước lưới (MNIST config 1) |
| `num_weights` (W) | 4 | số trọng số mỗi neuron |
| `max_tick_offset` (T) | 16 | số word của scheduler |
| `neuron_reset_type` | 1 | 0: `V < th_neg`, 1: `V <= th_neg` |
| `*_trace_verbosity` | 0 | giữ lại cho giống config gốc |
| `bits` | 9 | độ rộng các trường số |
| `sram_capacity_bytes` | 4096 | dung lượng CSRAM mỗi core |
| `row_scan` | `all` | `all` \| `used`: quét mọi dòng hay chỉ dòng có neuron |
| `axon_scan` | `all` | `all` \| `active`: AND cả A axon hay chỉ axon có spike |
| `writeback` | `full_row` | `full_row` \| `potential`: ghi lại cả dòng hay chỉ trường v |
| `skip_idle_cores` | 0 | 1 = bỏ qua core không có spike |

10 khóa đầu giống `simulator/config.json` gốc. Giá trị mặc định cho kết quả
giống hệt simulator gốc.

Một dòng CSRAM (một neuron) có `A + bits*(5+W) + 1 + 2*bits + log2(A) + log2(T)`
bit, mặc định là 368 bit = 46 byte. Số dòng vừa SRAM là `floor(cap*8/368)`:

| Dung lượng | Số dòng |
| --- | --- |
| 4 KB | 89 |
| 16 KB | 356 |
| 64 KB | 1424 |

## Profiler

Profiler đếm 10 loại sự kiện: `SRAM_READ`, `SRAM_WRITE`, `SCHED_READ`,
`SCHED_WRITE`, `SCHED_CLEAR`, `OP_AND`, `OP_ADD`, `PKT_SEND`, `PKT_HOP`,
`PKT_DELIVER`.

- Đếm theo từng (core, sự kiện), đơn vị là **bit**. Chỉ khi xuất CSV mới đổi sang
  byte bằng `bits_to_bytes`.
- `events.csv` ghi một dòng cho mỗi lần đếm: `tick,core,event,count,bits,bytes`.
- `summary.csv` ghi tổng theo từng sự kiện: `event,count,bits,bytes`.
  Tổng của `events.csv` luôn bằng `summary.csv`.
- Mọi hàm `prof_*` nhận `p == NULL` sẽ không làm gì. Gọi lỗi thì trả mã âm và
  không được đếm.
- Chỉ các hàm "cửa" sau mới gọi profiler: `core_sram_read/write`,
  `sched_read_current/clear_current/write`, `neuron_block_run`, `noc_send`.
  Riêng `core_sram_row_mut` dùng khi nạp model và không bị đếm.

## Scheduler

Scheduler là một vòng `T` word, mỗi word `A` bit. Biến `curr` bắt đầu ở `T-1`,
và mỗi tick `sched_advance` tăng `curr` thêm 1 (mod T).

`sched_write(axon, d)` ghi vào word `(curr+1+d) mod T`, tức spike được xử lý ở
tick t+1+d. Các trường hợp đặc biệt:

- `d = T-1`: trả `SCHED_DROP_CURRENT`, vì word đó đang được xử lý.
- Bit đã bằng 1: trả `SCHED_DROP_DUP`.

Cả hai trường hợp trên đều không được đếm.

## Module và phân công

| Module | File | Trạng thái | Task | Phụ trách |
| --- | --- | --- | --- | --- |
| Mã trạng thái | `ranc_status.h/.c` | xong | T06 | B |
| Config | `ranc_config.h/.c`, `configs/default.json` | xong | T06 | B |
| Profiler | `profiler.h/.c` | xong (khung) | T06, T28/T35 | B |
| CSRAM | `core_sram.h/.c` | xong | T06 | B |
| Scheduler | `scheduler.h/.c` | xong | T06 | B |
| Core + lưới | `core.h/.c`, `grid.h/.c` | xong | T06 | B |
| Output bus | `output_bus.h/.c` | xong | T06 | A (output/pooling) |
| Nạp model | `model.h` → `model_json_load` | stub | T08/T11 | B |
| Neuron block | `neuron_block.h` → `neuron_block_run` | stub | T13 | A |
| Core controller | `core_controller.h` → `core_controller_tick` | stub | T19 | B |
| Router / NoC (XY) | `noc.h` → `noc_send` | stub | T22 | B |
| Vòng lặp tick | `sim.h` → `sim_run` | stub | T21/T24 | Chung |
| CLI | `src/main.c` | xong | T06 | Chung |
| Test, benchmark, báo cáo | `tests/` | đang làm | | Chung |

Khi làm thật một stub:

1. Chuyển hàm đó từ `src/stubs.c` sang file riêng (ví dụ `src/noc.c`).
2. Viết `tests/test_<module>.c`.
3. Bỏ dòng tương ứng trong test `stubs_link_and_report` (`tests/test_grid.c`).

Header trong `include/` là "hợp đồng" giữa các module. Nếu sửa header thì
ghi rõ trong mô tả PR.

## Cấu trúc thư mục

```text
include/              header công khai (hợp đồng giữa các module)
src/                  mã nguồn; stubs.c chứa các hàm chưa làm
tests/                test_*.c (mỗi file một chương trình), test_util.h (CHECK, CHECK_EQ, RUN)
configs/              default.json
fixtures/             dữ liệu cho test
third_party/cjson/    cJSON v1.7.18
```
