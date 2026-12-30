# RANC simulator (C)

Đây là bản viết lại bằng C11 của simulator kiến trúc neuromorphic RANC
(bản gốc C++: <https://github.com/UA-RCL/RANC>, thư mục `simulator/src`).
Bản này có thêm bộ đếm load / compute / store, số phép toán, số bit/byte SRAM
và packet/hop. Mọi kích thước phần cứng và chiến lược đếm đều chỉnh được
bằng config.

Trạng thái hiện tại:

- **T06**: phần hạ tầng đã xong và có test, gồm config, profiler, CSRAM,
  scheduler, lưới core và output bus.
- **T08**: nạp model `input.json` (định dạng RANC gốc) và `model_meta.json`.
- **T11**: ánh xạ ảnh MNIST 784 pixel thành packet đầu vào cho config 1.
- **T13**: neuron block (A).
- **T19**: core controller: đọc scheduler, quét dòng CSRAM, gọi neuron block,
  gửi spike, ghi lại dòng.
- **T22**: NoC định tuyến XY (X trước, Y sau), đếm packet/hop.
- **T24**: vòng lặp tick `sim_run`, ghi `output.txt`, `summary.csv`,
  `events.csv`. Output **giống hệt simulator RANC gốc** trên các input
  trong `fixtures/` (xem `fixtures/golden/README.md`).
- **T26/T27**: chạy ảnh MNIST đầu-cuối (`--mnist`), dự đoán lớp bằng
  OutputCollector + AdditivePooling (A), ghi `predictions.csv`.
- **T28/T30, T35/T36**: bảng benchmark, quét tham số, đồ thị (`results/`).
- **T32/T39**: kiểm chứng số đếm (`docs/kiem_chung.md`).
- **T37**: chốt định dạng config; **T42**: `docs/bao_cao_phan_B.md`;
  **T43**: `scripts/demo.py`.

## Build và test

Cần `gcc` (C11) và GNU `make`.

```sh
make            # -> build/ranc_sim
make test       # build ranc_sim, chạy mọi tests/test_*.c và tests/test_cli.sh;
                #   qua hết thì in "TAT CA TEST DEU QUA"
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

## Kiến trúc mô phỏng

Lưới `num_cores_x × num_cores_y` ô; mỗi ô là một core RANC hoặc output bus.
Mỗi core có CSRAM (1 dòng = 1 neuron), scheduler (T word × A bit), loại của
từng axon, và router. Mỗi tick (`sim_run`, giống `rancgrid.cpp` gốc):

```text
tick t:  mọi core: scheduler sang word kế tiếp
         output bus: in dòng của tick t-1 (rồi xóa)
         bơm packet đầu vào của tick t qua router của core (0,0)
         mọi core theo chỉ số tăng dần: core_controller_tick
             sched_read_current                          -> SCHED_READ
             với mỗi dòng quét (row_scan):
                 core_sram_read                          -> SRAM_READ
                 csram_row_decode
                 neuron_block_run (A): AND + cộng weight  -> OP_AND, OP_ADD
                 nếu bắn: noc_send (X trước rồi Y)       -> PKT_SEND/HOP/DELIVER
                          -> sched_write ở core đích      -> SCHED_WRITE
                          -> hoặc output bus
                 ghi lại dòng (writeback)                 -> SRAM_WRITE
             sched_clear_current                          -> SCHED_CLEAR
```

Mọi kích thước (A, N, W, T, bits, lưới, dung lượng SRAM) và chiến lược
(`row_scan`, `axon_scan`, `writeback`, `skip_idle_cores`) đọc từ config, nên
có thể đổi bằng `--set` mà không cần build lại.

## Chạy

```sh
./build/ranc_sim [--config configs/default.json] [--set key=value ...] \
                 [--model input.json] [--ticks 16] [--out build/out]
```

Ví dụ:

```text
$ ./build/ranc_sim
ranc_sim: cau hinh configs/default.json
  luoi core       : 4 x 3 (12 core)
  core            : 256 axon, 256 neuron, 4 trong so, 9 bit, T = 16
  dong CSRAM      : 368 bit (46.000 byte)
  dung luong SRAM : 11776 byte -> so dong SRAM = 256
  chien luoc      : row_scan=all axon_scan=all writeback=full_row skip_idle_cores=0
  mo phong        : 16 tick, ket qua -> build/out
model_json_load: bo qua (khong co --model, luoi rong)
sim_run: ok
tong ket (build/out/summary.csv):
  SRAM_READ    count = 49152        bits = 18087936       bytes = 2260992.000
  ...
```

Thư mục `--out` (mặc định `build/out`) chứa:

| File | Nội dung |
| --- | --- |
| `output.txt` | mỗi tick một dòng, mỗi cổng output bus một số 0/1 + dấu cách (giống file output của RANC gốc, trừ BOM UTF-8 ở đầu file gốc). Dòng 1 toàn 0; dòng t+1 là spike sinh ra ở tick t |
| `summary.csv` | tổng từng sự kiện: `event,count,bits,bytes` |
| `events.csv` | mỗi lần đếm một dòng: `tick,core,event,count,bits,bytes` (rất lớn; tắt bằng `--no-events`). Tick 0 = packet bơm trước tick 1 |
| `per_core.csv` | tổng theo từng (core, sự kiện): `core,x,y,event,count,bits,bytes` (12 × 10 dòng với lưới 4 × 3) |
| `calls.csv` | số lần gọi load / compute / store và chu kỳ mô phỏng theo core: `core,x,y,call,count,cycles` |

`--bench <file> --label <tên>` thêm **một dòng** vào file CSV benchmark (tạo
tiêu đề nếu file chưa có), gồm:

- `label` và mọi tham số cấu hình (`num_neurons` … `skip_idle_cores`), `ticks`;
- kích thước suy ra: `row_bits`, `sram_rows`, `packet_bits`;
- `<SỰ_KIỆN>_count`, `<SỰ_KIỆN>_bits` cho cả 10 sự kiện;
- 4 nhóm để vẽ đồ thị:

| Nhóm | Gồm |
| --- | --- |
| `load` | `SRAM_READ` + `SCHED_READ` |
| `store` | `SRAM_WRITE` + `SCHED_WRITE` + `SCHED_CLEAR` |
| `compute` | `OP_AND` + `OP_ADD` |
| `comm` | `PKT_SEND` + `PKT_HOP` + `PKT_DELIVER` |

Đối soát: tổng từng sự kiện trong `events.csv` = `summary.csv` = cột tương ứng
trong dòng benchmark (`tests/test_bench.c` kiểm tra).

Mã thoát:

| Mã | Ý nghĩa |
| --- | --- |
| 0 | thành công |
| 1 | lỗi cấu hình, khởi tạo hoặc mô phỏng |
| 2 | sai tham số dòng lệnh |
| 3 | chạy tới một hàm chưa cài đặt (`not implemented`); hiện không còn hàm nào như vậy |

Thí nghiệm với SRAM nhỏ hơn thì dùng `--set`. Chương trình chỉ **cảnh báo**,
không coi đây là lỗi:

```text
$ ./build/ranc_sim --set sram_capacity_bytes=4096
  ...
  dung luong SRAM : 4096 byte -> so dong SRAM = 89
canh bao: SRAM 4096 byte chi chua 89 dong (368 bit/dong) < num_neurons = 256;
          model dung qua 89 neuron/core se bi tu choi khi nap
```

Lỗi thật chỉ xảy ra khi nạp một model có core dùng nhiều neuron hơn số dòng
SRAM: `model_json_load` khi đó trả `RANC_ERR_CAPACITY`.

Nạp model:

```text
$ ./build/ranc_sim --model fixtures/two_core.json
  ...
model_json_load: ok (2 core, 4 packet trong 3 tick, output bus (0,2) x 2)
sim_run: ok

$ ./build/ranc_sim --model fixtures/bad_range.json
  ...
loi: model_json_load that bai: out of range (ma -2)
     core (0,0) neuron 0: gia tri vuot do rong 9 bit (co dau: [-256, 255])
```

## Quét tham số và vẽ đồ thị (T35/T36)

```sh
make
python scripts/sweep.py        # số axon, neuron, bit, SRAM, chiến lược
python scripts/sweep_arch.py   # compute unit và tile
python scripts/sweep_combo.py  # cộng dồn, quét chéo + Pareto, 10.000 ảnh
```

Cả ba cần `data/mnist` (xem mục "Chạy ảnh MNIST"); trên Linux mỗi script mất từ
vài giây đến khoảng 2 phút. Kết quả ở `results/`: `benchmark.csv`, `sram_fit.csv`
và `plots/`; `arch/`; `combo/`. Chỉ cần Python 3, không cần thư viện ngoài. Nhận xét kết
quả: `results/README.md`; kiểm chứng: `docs/kiem_chung.md`.

## Demo (T43)

```sh
python scripts/demo.py [--images 10] [--out results/demo]
```

Chạy baseline (config gốc) và một thí nghiệm (`row_scan=used`,
`writeback=potential`) trên cùng workload (10 ảnh MNIST qua model đã huấn luyện nếu có `data/mnist`,
nếu không thì `fixtures/rand_s1.json`). Mỗi lần chạy lưu vào
`results/demo/<thời gian>/`: với từng lần chạy có `output.txt`, `summary.csv`,
`per_core.csv`, `events.csv`, `predictions.csv`, `log.txt` và `config.json` đã
dùng; thêm `benchmark.csv` và `so_sanh.txt` (bảng so sánh, output có giống
nhau không). Thư mục `results/demo/` không đưa vào git.

## Chạy ảnh MNIST (T26/T27)

```sh
# 1. Tải tập test MNIST (thư mục data/mnist bị gitignore)
mkdir -p data/mnist && cd data/mnist
curl -LO https://ossci-datasets.s3.amazonaws.com/mnist/t10k-images-idx3-ubyte.gz
curl -LO https://ossci-datasets.s3.amazonaws.com/mnist/t10k-labels-idx1-ubyte.gz
gzip -d *.gz && cd ../..

# 2. Model hình dạng config 1 (4 core 256x64 -> 1 core 256x250 -> output bus 250)
python scripts/gen_config1_model.py 1 build/config1_synth.json

# 3. Chạy 3 ảnh đầu: ảnh k -> packet ở tick k, kết quả ở dòng k+3 của output.txt
./build/ranc_sim --model build/config1_synth.json \
                 --mnist data/mnist/t10k-images-idx3-ubyte --images 3 --out build/mnist
```

- `--mnist` ánh xạ ảnh thành packet theo config 1 (`input_map.h`): lát cắt
  `[176j, 176j+256)` vào core `(j, 0)`, pixel ≥ 128 thì có spike.
- `--first k`, `--images n`: chọn ảnh; không có `--ticks` thì chạy `n + 2` tick.
- `--meta <file>`: đổi cách cắt ảnh (mặc định là meta của config 1).
- Thêm `--bench results/x.csv --label ten` để ghi số đo vào bảng benchmark.
- **Dự đoán lớp (T27):** khi model có output bus, mỗi ảnh được gom spike
  bằng `OutputCollector` và cộng điểm bằng `AdditivePooling` (code của A),
  in lớp dự đoán, nhãn và độ chính xác; ghi `<out>/predictions.csv`
  (`image,label,prediction,correct,score_0..score_9`). Nhãn lấy từ
  `--labels <file>` hoặc tự đoán từ tên file ảnh. `--latency L` (mặc định 2
  = số lớp của config 1): spike của ảnh k ra output bus ở tick k + L.
- **Model đã huấn luyện:** thay `--model` bằng `mnist_output/mnist_config_1.json`
  (92,19% trên 10.000 ảnh). File này có sẵn packet của 100 ảnh đầu; khi có
  `--mnist`, chương trình bỏ các packet đó và chỉ dùng ảnh được chọn.
- **Lưu ý:** `gen_config1_model.py` tạo trọng số ngẫu nhiên có seed, **không
  phải model đã huấn luyện**. Model này đủ để chạy cả đường ống và đo số phép
  toán/load/store (các số đếm chỉ phụ thuộc kích thước và số spike).
- Đã đối chiếu: 3 ảnh đầu của tập test qua model trên cho `output.txt` giống
  từng byte với simulator RANC gốc chạy cùng model + packet.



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
| `sram_capacity_bytes` | 11776 | dung lượng CSRAM mỗi core (256 dòng × 46 byte) |
| `row_scan` | `all` | `all` \| `used`: quét mọi dòng hay chỉ dòng có neuron |
| `axon_scan` | `all` | `all` \| `active`: AND cả A axon hay chỉ axon có spike (tile không có spike thì không đọc) |
| `writeback` | `full_row` | `full_row` \| `potential`: ghi lại cả dòng hay chỉ trường v |
| `skip_idle_cores` | 0 | 1 = bỏ qua core không có spike |
| `num_compute_units` (P) | 1 | số neuron tính song song trong một core |
| `tile_neurons` | 1 | số dòng (neuron) mỗi tile |
| `tile_axons` | 0 | số cột (axon) mỗi tile, 0 = cả A |

10 khóa đầu giống `simulator/config.json` gốc. Giá trị mặc định cho kết quả
giống hệt simulator gốc.

Một dòng CSRAM (một neuron) có `A + bits*(5+W) + 1 + 2*bits + log2(A) + log2(T)`
bit, mặc định là 368 bit = 46 byte. Số dòng vừa SRAM là `floor(cap*8/368)`:

| Dung lượng | Số dòng |
| --- | --- |
| 4 KB | 89 |
| 11776 byte (mặc định) | 256 |
| 16 KB | 356 |
| 64 KB | 1424 |

## Tile và compute unit (T34, E1/E2)

Crossbar N × A của mỗi core được cắt thành các tile `tile_neurons` ×
`tile_axons`. Mỗi nhóm `tile_neurons` dòng: đọc (load) và tính (compute) lần
lượt từng tile theo trục axon, giữ tổng dở dang, rồi ghi lại (store) một lần.
`num_compute_units` neuron của tile được tính cùng lúc.

| Đại lượng | Cách đếm |
| --- | --- |
| `load_calls`, `compute_calls` | 1 mỗi tile (tile đầu của nhóm đọc thêm phần tham số neuron) |
| `store_calls` | 1 mỗi nhóm |
| `load_cycles` | 1 chu kỳ mỗi dòng đọc (SRAM một cổng) |
| `compute_cycles` | ceil(số dòng / P) × số axon xét |
| `store_cycles` | 1 chu kỳ mỗi dòng ghi |
| `sim_cycles` | mỗi tick lấy core chậm nhất (cộng thêm 2 chu kỳ điều khiển), rồi cộng các tick |

Mặc định (tile 1 × 256, P = 1) ra đúng 66 050 chu kỳ mỗi tick như công thức
2.4 của luận văn RANC, và mọi số đếm cũ giữ nguyên. Tile, P và `axon_scan`
chỉ đổi số đếm, không đổi output (`tests/test_tile_engine.c`).

```sh
# thử một cấu hình
./build/ranc_sim --model mnist_output/mnist_config_1.json \
    --mnist data/mnist/t10k-images-idx3-ubyte --images 100 --no-events \
    --set row_scan=used --set axon_scan=active \
    --set tile_neurons=32 --set tile_axons=32 --set num_compute_units=8

# chạy cả hai thí nghiệm, vẽ lại đồ thị (vài giây trên Linux)
python scripts/sweep_arch.py

# đối chiếu từng spike với mô hình Python độc lập (output của lệnh đầu)
python scripts/ref_model.py build/out/output.txt
```

## Tùy chọn dòng lệnh (đầy đủ)

| Tùy chọn | Ý nghĩa |
| --- | --- |
| `--config <file>` | config JSON (mặc định `configs/default.json`) |
| `--set key=value` | ghi đè một khóa config (lặp lại được, tối đa 64) |
| `--model <file>` | model `input.json` |
| `--ticks <n>` | số tick (mặc định 16; với `--mnist` mặc định là `n + latency`) |
| `--out <thư mục>` | nơi ghi kết quả (tự tạo, kể cả thư mục cha) |
| `--no-events` | không ghi `events.csv` |
| `--bench <file>` / `--label <tên>` | thêm một dòng benchmark |
| `--mnist <file>` | ảnh MNIST dạng IDX → packet (config 1) |
| `--first <k>` / `--images <n>` | chọn ảnh |
| `--meta <file>` | `model_meta.json` (mặc định meta config 1) |
| `--labels <file>` | file nhãn IDX (mặc định đoán từ tên file ảnh) |
| `--latency <L>` | số lớp của mạng (mặc định 2) |

## Định dạng config (đã chốt, T37)

Từ T37 định dạng `configs/*.json` được giữ cố định; T34 thêm ba khóa
`num_compute_units`, `tile_neurons`, `tile_axons` (tổng cộng 19 khóa) với mặc
định giữ nguyên hành vi cũ. Không đổi tên khóa đã có. Khóa lạ bị báo lỗi, nên một file
config viết hôm nay vẫn đọc được ở các phiên bản sau. Muốn thí nghiệm thì dùng
`--set` hoặc tạo file config riêng.

## Giới hạn

- NoC giao packet ngay trong tick (giống bản gốc): không mô phỏng trễ hay tắc
  nghẽn; chỉ đếm số hop.
- Chu kỳ mô phỏng là mô hình (xem "Tile và compute unit"), không phải số đo
  trên RTL: không pipeline, không tính trễ NoC.
- `skip_idle_cores = 1` có thể đổi output khi neuron tự bắn được mà không cần
  spike vào (leak ≥ 0 và ngưỡng 0, như model TEA).
- Model đã huấn luyện chỉ có cho config 1 (`mnist_output/mnist_config_1.json`),
  cần 256 axon và 250 neuron mỗi core nên không chạy được với core nhỏ hơn.
- Simulator gốc in cảnh báo khi spike trùng hoặc packet rơi vào word đang xử
  lý; bản này bỏ các spike đó y như bản gốc nhưng không in cảnh báo.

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

## Cách đếm

Mọi số đếm đều tính bằng **bit**. Chỉ khi xuất CSV mới đổi sang byte, bằng
`bits_to_bytes(bits) = bits / 8`, ghi 3 chữ số thập phân nên luôn chính xác.

| Sự kiện | Hàm gọi | count | bits mỗi lần |
| --- | --- | --- | --- |
| `SRAM_READ` | `core_sram_read` | 1 | `row_bits` (368) |
| `SRAM_WRITE` | `core_sram_write` | 1 | `row_bits` (368) |
| `SCHED_READ` | `sched_read_current` | 1 | A (256) |
| `SCHED_WRITE` | `sched_write` | 1 | **1** (chỉ đặt 1 bit) |
| `SCHED_CLEAR` | `sched_clear_current` | 1 | A (256) |
| `OP_AND` | `neuron_block_run` | 1 mỗi neuron | A (256) |
| `OP_ADD` | `neuron_block_run` | số axon tích cực + 1 (leak) | số phép × `bits` (9) |
| `PKT_SEND` | `noc_send` (ô nguồn) | 1 | `noc_packet_bits` = 2·bits + log2 A + log2 T (30) |
| `PKT_HOP` | `noc_send` (ô packet vừa rời khỏi) | 1 mỗi liên kết, \|dx\|+\|dy\| mỗi packet | 30 |
| `PKT_DELIVER` | `noc_send` (ô đích, kể cả output bus) | 1 | 30 |

Những thứ **không** được đếm:

- `sched_write` trả `SCHED_DROP_CURRENT` hoặc `SCHED_DROP_DUP`;
- mọi lời gọi lỗi (trả mã âm);
- nạp model (`core_sram_row_mut`) và khởi tạo dòng mặc định.

## Scheduler

Scheduler là một vòng `T` word, mỗi word `A` bit. Biến `curr` bắt đầu ở `T-1`,
và mỗi tick `sched_advance` tăng `curr` thêm 1 (mod T).

`sched_write(axon, d)` ghi vào word `(curr+1+d) mod T`, tức spike được xử lý ở
tick t+1+d. Các trường hợp đặc biệt:

- `d = T-1`: trả `SCHED_DROP_CURRENT`, vì word đó đang được xử lý.
- Bit đã bằng 1: trả `SCHED_DROP_DUP`.

Cả hai trường hợp trên đều không được đếm.

## Model (`input.json`, T08)

Định dạng giống hệt file `input.json` mà RANC gốc sinh ra
(`rancutils.serialization.save`):

```text
{
  "packets":    [ [ {"destination_core": [x, y], "destination_axon": a, "destination_tick": d}, ... ],
                  ... ],
  "output_bus": { "coordinates": [x, y], "num_outputs": n },
  "cores": [ { "coordinates": [x, y],
               "axons": [loai axon 0..W-1, ...],
               "connections": [[0/1 theo axon], ...],
               "neurons": [ { "current_potential", "reset_potential", "weights": [...],
                              "leak", "positive_threshold", "negative_threshold",
                              "reset_mode", "destination_core_offset": [dx, dy],
                              "destination_axon", "destination_tick" }, ... ] } ]
}
```

- `packets[k]` được bơm vào ở tick k (`packets[0]` trước tick 1). Packet đầu vào
  dùng tọa độ tuyệt đối, còn neuron dùng offset tương đối.
- Mảng ngắn hơn (`connections`, một hàng connection, `axons`, `weights`) thì
  phần thiếu là 0.
- Dòng CSRAM không dùng và mọi ô không có trong JSON là **dòng mặc định**:
  `th_pos = 1`, không có connection, nên không bao giờ bắn.
- Ô output bus không chạy như core. Neuron gửi tới ô đó phải có
  `destination_axon < num_outputs`.
- Model được ghi vào CSRAM bằng `core_sram_row_mut`, nên **không được đếm**.

Các kiểm tra khi nạp (lỗi thì trả mã âm, còn lưới và model giữ nguyên):

| Kiểm tra | Mã lỗi |
| --- | --- |
| thiếu khóa, sai kiểu, số không nguyên | `RANC_ERR_ARG` |
| `neurons`/`connections` > N, hàng connection hoặc `axons` > A, `weights` > W | `RANC_ERR_RANGE` |
| tọa độ core / output bus / đích neuron / đích packet ngoài lưới | `RANC_ERR_RANGE` |
| giá trị vượt `bits` bit (có dấu), `reset_mode` ∉ {0,1}, tick ≥ T, axon ≥ A | `RANC_ERR_RANGE` |
| core trùng tọa độ, core đè lên ô output bus | `RANC_ERR_ARG` |
| số neuron của một core > số dòng SRAM | `RANC_ERR_CAPACITY` |

Thông báo chi tiết nằm trong `model.error`, ví dụ
`core (0,0) neuron 1: destination_tick = 16 ngoai [0, 16)`.

`model_meta.json` mô tả cách đưa ảnh vào và cách gom kết quả:

```json
{ "input_slices": [[0, 256], [176, 432], [352, 608], [528, 784]],
  "num_classes": 10, "pooling_step": 10 }
```

## Ánh xạ ảnh MNIST (T11)

`input_map_image` / `input_map_images` làm giống `create_packets` của RANC gốc:

- lát cắt j (`[176j, 176j+256)` trong config 1) đi vào core `(j, 0)`;
- pixel `start + i` đi vào axon i;
- pixel ≥ 128 (tức `round(pixel/255) == 1`) sinh một packet có
  `destination_tick = 0`;
- ảnh k được bơm ở tick k, nên chạy N ảnh cần `--ticks N+2`.

Pixel 176..255 nằm trong cả core 0 và core 1, và pixel 783 đi vào core 3,
axon 255.

## Hợp đồng A–B (`neuron_block_run`)

B (core controller) gọi, A (neuron block) cài đặt ở T13. Chi tiết xem
comment trong `include/neuron_block.h`.

```c
int neuron_block_run(const ranc_config *cfg, csram_row_t *row,
                     const uint64_t *axon_spikes, const uint8_t *axon_type,
                     profiler_t *prof, uint32_t core_id, bool *fired);
```

1. **Phạm vi.** Mỗi lần gọi tính 1 neuron trong 1 tick. `row` do B đã giải mã
   (`core_sram_read` → `csram_row_decode`). A sửa thẳng `row->v`. Hàm luôn ghi
   `*fired` (`true` nếu neuron bắn).
2. **Thứ tự tính** (giống RANC gốc):
   1. AND(connection, spike): axon i được tính khi `conn[i]` và `spike[i]`
      đều bằng 1;
   2. cộng `weights[axon_type[i]]` cho mỗi axon được tính;
   3. cộng `leak` (luôn cộng, kể cả khi không có spike);
   4. so ngưỡng: `v >= th_pos` thì bắn;
   5. reset theo `reset_mode`:
      - khi bắn: mode 0 đặt `v = v_reset`, mode 1 đặt `v -= th_pos`;
      - phía âm (`v < th_neg` nếu `neuron_reset_type` = 0, `v <= th_neg`
        nếu = 1): mode 0 đặt `v = -v_reset`, mode 1 đặt `v -= th_neg`.
3. **Phân công đếm.**
   - A đếm `OP_AND` (1 phép rộng A bit) và `OP_ADD` (số axon tích cực + 1
     phép, mỗi phép rộng `bits` bit) qua `prof`.
   - B đếm `SRAM_READ/WRITE`, `SCHED_*`, `PKT_*`.
   - Hàm không đọc/ghi SRAM và không tạo packet. Nếu `*fired` thì B tạo packet
     từ `dx`, `dy`, `dst_axon`, `dst_tick`.
4. **Giá trị trả về.**
   - `RANC_OK` khi thành công.
   - `RANC_ERR_ARG`: con trỏ `NULL`, hoặc `core_id` ngoài profiler.
   - `RANC_ERR_RANGE`: `axon_type` ≥ W, hoặc `v` cuối không vừa `bits` bit có
     dấu (báo lỗi, không cắt bớt).
   - Khi lỗi: `row` giữ nguyên, không đếm gì.
   - `prof == NULL` thì không đếm.

So với bản phác thảo ban đầu, chữ ký có hai chỗ khác:

- thêm `axon_type` để chọn weight theo loại axon;
- `axon_spikes` là bitvec `uint64_t` (lấy thẳng từ `sched_read_current`),
  để AND với `row->conn` theo từng word.

Hàm đã được A cài đặt ở T13 (`src/neuron_block.c`); `tests/test_neuron_block.c`
kiểm tra ca 4 axon × 2 neuron với số liệu tính tay. Core controller
gọi hai bước của hàm này (`neuron_block_accumulate`, `neuron_block_fire`) qua
`tile_engine`.

## Module và phân công

| Module | File | Trạng thái | Task | Phụ trách |
| --- | --- | --- | --- | --- |
| Mã trạng thái | `ranc_status.h/.c` | xong | T06 | B |
| Config | `ranc_config.h/.c`, `configs/default.json` | xong | T06 | B |
| Profiler | `profiler.h/.c` | xong (khung) | T06, T28/T35 | B |
| CSRAM | `core_sram.h/.c` | xong | T06 | B |
| Mã hóa dòng CSRAM | `csram_row.h/.c` | xong | T08 | B (A dùng trong neuron block) |
| Scheduler | `scheduler.h/.c` | xong | T06 | B |
| Core + lưới | `core.h/.c`, `grid.h/.c` | xong | T06 | B |
| Output bus | `output_bus.h/.c` | xong | T06 | A (output/pooling) |
| Nạp model + meta | `model_json.h/.c` | xong | T08 | B |
| Ánh xạ ảnh → packet | `input_map.h/.c` | xong | T11 | B |
| Tiện ích JSON | `json_util.h/.c` | xong | T08 | B |
| Neuron block | `neuron_block.h/.c` | xong | T13 | A |
| Tile + compute unit | `tile_engine.h/.c` | xong | T34 | A |
| Core controller | `core_controller.h/.c` | xong | T19 | B |
| Router / NoC (XY) | `noc.h/.c` | xong | T22 | B |
| Vòng lặp tick | `sim.h/.c` | xong, khớp bản gốc | T21/T24 | Chung |
| Gom output + pooling | `output_collector.h/.c`, `additive_pooling.h/.c` | xong | T23 | A |
| Dự đoán lớp (`--mnist`) | `predict.h/.c` | xong | T27 | B |
| Benchmark CSV | `bench.h/.c` | xong | T28/T30 | B |
| CLI | `src/main.c` | xong | T06 | Chung |
| Quét tham số, đồ thị | `scripts/sweep.py`, `scripts/plot.py` | xong | T35/T36 | B |
| Thí nghiệm E1/E2 | `scripts/sweep_arch.py` | xong | T34 | A |
| Quét chéo, Pareto, 10.000 ảnh | `scripts/sweep_combo.py` | xong | – | A |
| Mô hình tham chiếu Python | `scripts/ref_model.py` | xong | T09/T33 | A |
| Kiểm chứng | `tests/test_sim.c`, `test_metrics.c`, `docs/kiem_chung.md` | xong | T32/T39 | B |
| Demo | `scripts/demo.py` | xong | T43 | B |

Header trong `include/` là "hợp đồng" giữa các module. Nếu sửa header thì
ghi rõ trong mô tả PR.

## Cấu trúc thư mục

```text
include/              header công khai (hợp đồng giữa các module)
src/                  mã nguồn
tests/                test_*.c (mỗi file một chương trình), test_util.h (CHECK, CHECK_EQ, RUN),
                      test_cli.sh (chạy build/ranc_sim)
configs/              default.json
fixtures/             dữ liệu cho test: two_core.json, rand_s*.json, model_meta.json, bad_*.json
fixtures/golden/      output chuẩn sinh bằng simulator RANC gốc
scripts/              gen_fixture.py, gen_config1_model.py (sinh model có seed),
                      sweep.py (quét tham số), sweep_arch.py (E1/E2),
                      sweep_combo.py (cộng dồn, quét chéo, 10.000 ảnh),
                      ref_model.py (đối chiếu Python), plot.py (vẽ đồ thị SVG)
results/              benchmark.csv + plots/*.svg + README.md (nhận xét),
                      arch/ (E1/E2: CSV + SVG), combo/ (quét chéo, Pareto)
docs/                 kiem_chung.md (đối chiếu bản gốc, công thức đếm),
                      bao_cao_phan_B.md (kết quả đo cho báo cáo),
                      plan_slide.md (plan làm slide, chia việc A và B)
third_party/cjson/    cJSON v1.7.18
```
