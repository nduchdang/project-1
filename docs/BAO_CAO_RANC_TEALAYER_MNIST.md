# BÁO CÁO KỸ THUẬT
## Mô phỏng hành vi RANC bằng ngôn ngữ C và triển khai mô hình TeaLayer trên bộ dữ liệu MNIST

**Thời điểm tổng hợp:** 22/12/2026
**Phạm vi:** Phần mềm mô phỏng RANC, tích hợp TeaLayer và đánh giá MNIST
**Ngôn ngữ triển khai:** C
**Ngôn ngữ tham chiếu:** Python

---

## Tóm tắt

Đề tài xây dựng một chương trình mô phỏng hành vi của kiến trúc RANC bằng ngôn ngữ C, đồng thời tích hợp mô hình TeaLayer đã huấn luyện để thực hiện bài toán phân loại chữ số viết tay trên MNIST. Công việc bao gồm phân tích hành vi TeaLayer, xây dựng các cấu trúc dữ liệu Tensor, triển khai xử lý neuron và Compute Engine, tích hợp các thành phần bộ nhớ và luồng xử lý của core, thu thập spike đầu ra, thực hiện AdditivePooling và chọn lớp dự đoán.

Trên tập kiểm tra gồm 10.000 ảnh MNIST, lần chạy được tổng hợp đạt 9.219 dự đoán đúng, tương ứng accuracy 92,19%. Kết quả dự đoán của chương trình C trùng với Python reference trên 10.000/10.000 mẫu (prediction agreement 100%). Đây là hai chỉ số khác nhau: accuracy phản ánh mức độ đúng so với nhãn thực tế, còn agreement phản ánh mức độ trùng khớp giữa hai chương trình.

Profiler đếm hoạt động Load, Compute và Store tại nơi thao tác xảy ra. Trên lần chạy 10.000 ảnh ở cấu hình gốc, Load và Store mỗi nhóm chiếm 34,0% tổng số bit, Compute 30,6% và truyền thông 1,3%. Hai thí nghiệm kiến trúc (số compute unit và kích thước tile) cho thấy có thể giảm số chu kỳ mô phỏng 9,7 lần và lưu lượng SRAM 11,8 lần mà output không đổi.

## 1. Giới thiệu

### 1.1. Bối cảnh

RANC là kiến trúc hướng đến xử lý mạng neuron thông qua các core, neuron, axon, bộ nhớ cục bộ và cơ chế truyền packet. Để nghiên cứu hành vi của kiến trúc và kiểm tra khả năng triển khai một workload cụ thể, đề tài xây dựng mô hình mô phỏng bằng C.

TeaLayer là thành phần mạng neuron được sử dụng trong ví dụ phân loại MNIST. Việc triển khai TeaLayer trong C cho phép đánh giá khả năng tái hiện hành vi suy luận của mô hình trong môi trường mô phỏng RANC.

### 1.2. Mục tiêu

Các mục tiêu chính:

1. Phân tích kiến trúc RANC và hành vi của TeaLayer từ mã nguồn tham chiếu.
2. Xây dựng các thành phần dữ liệu và tính toán cần thiết bằng C.
3. Mô phỏng các hoạt động neuron, core, bộ nhớ và luồng packet theo phạm vi dự án.
4. Tích hợp mô hình TeaLayer đã huấn luyện với dữ liệu MNIST.
5. Đối chiếu kết quả dự đoán C với Python reference.
6. Thu thập các chỉ số hoạt động Load, Compute, Store và các phép toán.
7. Đánh giá kết quả, nêu rõ phạm vi và giới hạn của mô phỏng.

### 1.3. Phạm vi và giả định

Đề tài tập trung vào mô phỏng phần mềm, không phải triển khai ASIC hoặc đo đạc trên chip RANC vật lý. Vì vậy, số tick mô phỏng, số packet và bộ đếm hoạt động phần mềm không được xem là thời gian trễ, năng lượng hay thông lượng của phần cứng thực tế.

Phần mô phỏng bộ nhớ tập trung vào Core SRAM và các hoạt động được triển khai trong repository. Không suy diễn số liệu DRAM, cache hit/miss hoặc năng lượng khi hệ thống không mô phỏng các thành phần đó.

## 2. Kiến trúc và luồng hoạt động

### 2.1. Các khối chức năng

Các khối chức năng chính được xem xét trong mô phỏng:

- **Core:** đơn vị thực thi chứa neuron, axon và trạng thái xử lý.
- **NeuronBlock:** xử lý kết nối, trọng số, điện thế neuron, leak, ngưỡng phát spike và reset.
- **Core SRAM:** vùng lưu trữ cục bộ phục vụ các thao tác đọc/ghi trong core.
- **Load/Store:** chuyển dữ liệu vào vùng xử lý và ghi kết quả/trạng thái.
- **Compute Engine:** thực hiện các phép tính và thống kê hoạt động tính toán.
- **Scheduler:** điều phối các hoạt động và packet theo tick.
- **Router/NoC:** chuyển packet giữa các vị trí core theo cấu hình.
- **Output collection:** thu thập spike đầu ra và chuyển thành điểm số phân loại.
- **Profiler:** ghi nhận các nhóm sự kiện phục vụ đánh giá hoạt động.

### 2.2. Luồng xử lý tổng quát

```text
MNIST IDX input
      |
      v
Load and validate image/label
      |
      v
Normalize and flatten (784 values)
      |
      v
Partition input according to model mapping
      |
      v
Load data / packet injection
      |
      v
Core + NeuronBlock + Compute
      |
      v
Scheduler / Router / packet processing
      |
      v
Collect output spikes
      |
      v
AdditivePooling
      |
      v
Argmax prediction
      |
      v
Compare with ground-truth and Python reference
      |
      v
Profiler summary / CSV results
```

Luồng trên mô tả các giai đoạn chức năng. Thứ tự và cách đồng bộ cụ thể được quyết định bởi cấu hình và implementation trong simulator.

## 3. Phân tích và triển khai TeaLayer

### 3.1. Đầu vào

Mỗi ảnh MNIST có kích thước 28 × 28 pixel, tương ứng 784 giá trị. Dữ liệu được chuyển về vector một chiều và chuẩn hóa về kiểu float32 trong khoảng [0, 1].

### 3.2. Quy tắc forward/inference

Theo phân tích TeaLayer reference, các bước chính gồm:

1. Làm tròn giá trị đầu vào theo cấu hình.
2. Làm tròn connection nếu cấu hình yêu cầu.
3. Giới hạn connection về khoảng [0, 1].
4. Kết hợp connection với static weight.
5. Tính tổng có trọng số cho từng neuron.
6. Cộng bias đã được xử lý theo quy tắc làm tròn.
7. Trong inference, tạo output nhị phân theo điều kiện `pre_activation >= 0`.

Quy tắc ngưỡng có nghĩa neuron tạo output 1 khi giá trị tiền kích hoạt lớn hơn hoặc bằng 0; ngược lại output bằng 0.

### 3.3. Triển khai bằng C

Các thành phần TeaLayer được tách thành các hàm để có thể kiểm thử độc lập:

- xử lý/làm tròn input;
- xử lý connection;
- tính weighted sum;
- áp dụng bias;
- tạo output inference;
- hàm forward kết hợp các bước.

Việc tách hàm giúp xác định sai khác theo từng giai đoạn thay vì chỉ kiểm tra kết quả cuối.

## 4. Các thành phần C đã triển khai

### 4.1. Tensor

Tensor quản lý vùng dữ liệu và metadata gồm con trỏ dữ liệu, số chiều, shape, dtype, số phần tử và số byte. Các thao tác chính gồm tạo Tensor, tạo Tensor zero, clone, kiểm tra hợp lệ, tính số phần tử/dung lượng và flatten.

Hai kiểu dữ liệu chính được sử dụng trong phạm vi triển khai là INT8 và FLOAT32. Kích thước phần tử tương ứng là 1 byte và 4 byte.

### 4.2. MNIST IDX loader

Bộ đọc MNIST xử lý dữ liệu ảnh và nhãn ở định dạng IDX. Các kiểm tra bao gồm magic number, số lượng mẫu, kích thước ảnh, tính hợp lệ của nhãn và số lượng pixel. Ảnh MNIST được chuyển thành dữ liệu đầu vào 784 phần tử phục vụ pipeline.

### 4.3. NeuronBlock

NeuronBlock mô phỏng hoạt động tính toán của neuron theo cấu hình:

- kết hợp connection với trạng thái axon spike;
- cộng trọng số tương ứng với loại axon;
- cập nhật điện thế;
- áp dụng leak;
- so sánh với ngưỡng dương/âm theo chế độ reset;
- tạo cờ fired khi neuron phát spike.

Phần xử lý neuron được tách khỏi thao tác đọc/ghi SRAM và truyền packet để các tầng chức năng có thể được kiểm thử độc lập.

### 4.4. Compute Engine

Compute Engine cung cấp các hàm tính toán và thống kê:

- số lần gọi compute;
- số phép nhân (MUL);
- số phép cộng (ADD);
- số phép so sánh (CMP);
- tổng số phép toán số học, tính bằng MUL + ADD.

CMP được thống kê riêng và không cộng vào tổng phép toán số học theo định nghĩa trên.

### 4.5. Output collection, pooling và prediction

Spike đầu ra được thu thập theo vị trí neuron. AdditivePooling tổng hợp các output thành điểm số cho 10 lớp. Hàm prediction sử dụng argmax để chọn lớp có điểm số lớn nhất.

## 5. Ánh xạ TeaLayer lên RANC

### 5.1. Cấu hình Config 1

Theo cấu hình được phân tích, vector đầu vào 784 phần tử được chia thành bốn đoạn chồng lấn:

| Nhánh | Khoảng chỉ số input | Số phần tử |
|---|---:|---:|
| 1 | 0–255 | 256 |
| 2 | 176–431 | 256 |
| 3 | 352–607 | 256 |
| 4 | 528–783 | 256 |

Mỗi nhánh tương ứng 64 đơn vị đầu ra; bốn nhánh tạo vector ghép 256 phần tử trước khi đưa vào TeaLayer cuối gồm 250 đơn vị.

```text
 anh 784 pixel (pixel >= 128 -> spike)
   [0:256)      [176:432)    [352:608)    [528:784)
      |             |            |            |
      v             v            v            v
 core (0,0)    core (1,0)   core (2,0)   core (3,0)     lop 1: 256 axon x 64 neuron
   64 spike      64 spike     64 spike     64 spike
      |             |            |            |
 axon 0..63   axon 64..127 axon 128..191 axon 192..255
      +-------------+-----+------+------------+
                          v
                     core (0,1)                         lop 2: 256 axon x 250 neuron
                          |
                          v
                  output bus (0,2), 250 cong
                          |
        diem lop c = tong cong c, c+10, ..., c+240  ->  argmax
```

Các đoạn trên là các slice liên tiếp của vector flatten. Không nên diễn giải chúng thành bốn vùng crop 2D độc lập nếu không có bước chuyển đổi tương ứng.

### 5.2. Core và output

Cấu hình mô hình được đánh giá sử dụng 5 core và 250 output neuron trước bước pooling. OutputBus đóng vai trò xác định vị trí/đích thu thập output; việc cộng spike thành điểm số và chọn class được thực hiện ở bước xử lý output.

## 6. Kiểm thử và xác minh

### 6.1. Unit tests

Trong quá trình phát triển, các nhóm Tensor, TeaLayer, NeuronBlock và Compute Engine đã được kiểm thử độc lập. Kết quả được báo cáo trong các phiên làm việc:

- Tensor: các kiểm thử tạo, shape, dtype, flatten và tính hợp lệ đã chạy thành công.
- TeaLayer: các kiểm thử forward/inference đã chạy thành công.
- Compute Engine: ghi nhận 9 kiểm thử thành công.
- NeuronBlock và các thành phần tích hợp: đã có kiểm thử trong quá trình phát triển.

Không sử dụng các kết quả unit test riêng lẻ để khẳng định toàn bộ repository đã vượt qua một clean build/full regression nếu chưa lưu log tương ứng.

### 6.2. Đối chiếu C với Python reference

Trên lần đánh giá 10.000 ảnh, kết quả class prediction của C được đối chiếu với Python reference:

| Chỉ số | Kết quả |
|---|---:|
| Số mẫu đối chiếu | 10.000 |
| Số dự đoán C trùng Python | 10.000 |
| Số dự đoán sai khác | 0 |
| Prediction agreement | 100% |

Ngoài ra, `scripts/ref_model.py` tính lại mạng từ file model bằng Python thuần và so ở mức spike, chặt hơn mức class: 0 trên 2.500.000 giá trị output (10.000 ảnh × 250 cổng) khác nhau.

Prediction agreement 100% cho thấy hai chương trình trả về cùng class prediction trên các mẫu đã kiểm tra. Chỉ số này không có nghĩa accuracy trên nhãn thực tế bằng 100%.

## 7. Thực nghiệm MNIST

### 7.1. Thiết lập

- Dataset: MNIST test set.
- Số ảnh đánh giá: 10.000.
- Kích thước ảnh: 28 × 28.
- Số giá trị đầu vào sau flatten: 784.
- Số core sử dụng: 5.
- Số output neuron trước pooling: 250.
- Số lớp phân loại: 10.

### 7.2. Kết quả tổng thể

| Chỉ số | Kết quả |
|---|---:|
| Tổng số ảnh | 10.000 |
| Dự đoán đúng | 9.219 |
| Dự đoán sai | 781 |
| Accuracy | 92,19% |
| Prediction agreement C/Python | 100% |
| Số packet đầu vào (ảnh → core lớp 1) | 1.541.670 |
| Tổng số packet gửi (đầu vào + spike của neuron) | 3.572.129 |
| Tổng số tick mô phỏng | 10.002 |

Công thức accuracy:

\[
Accuracy = \frac{9219}{10000}\times100\% = 92.19\%
\]

Công thức prediction agreement:

\[
Agreement = \frac{10000}{10000}\times100\% = 100\%
\]

Accuracy đo mức độ dự đoán đúng so với nhãn thật. Agreement đo mức độ nhất quán giữa chương trình C và Python reference.

### 7.3. Accuracy theo từng lớp

| Chữ số | Accuracy |
|---|---:|
| 0 | 97,35% |
| 1 | 98,85% |
| 2 | 94,38% |
| 3 | 93,47% |
| 4 | 95,93% |
| 5 | 90,81% |
| 6 | 92,90% |
| 7 | 92,22% |
| 8 | 83,16% |
| 9 | 81,76% |

Các lớp 0 và 1 có accuracy cao nhất trong kết quả được ghi nhận. Hai lớp 8 và 9 có accuracy thấp hơn, cho thấy mô hình gặp khó khăn hơn với các chữ số này.

### 7.4. Artifact kết quả

Các artifact được ghi nhận trong quá trình đánh giá gồm thư mục `results/mnist_trained_eval_10000/` với các tệp:

- `README.md`: mô tả lần chạy và kết quả;
- `summary.csv`: kết quả tổng hợp;
- `per_core.csv`: thống kê theo core;
- `output.txt`: output chi tiết của simulator.

Các artifact cần được giữ cùng cấu hình và lệnh chạy tương ứng để hỗ trợ tái lập thực nghiệm.

## 8. Đo đạc hoạt động Load – Compute – Store

### 8.1. Quy tắc phân nhóm profiler

Profiler phân loại sự kiện theo các nhóm sau:

\[
Load = SRAM\_READ + SCHED\_READ
\]

\[
Compute = OP\_AND + OP\_ADD
\]

\[
Store = SRAM\_WRITE + SCHED\_WRITE + SCHED\_CLEAR
\]

Các bộ đếm trên cần được diễn giải theo đúng đơn vị và cách cộng dồn trong implementation profiler. Nếu profiler tích lũy số bit hoặc khối lượng dữ liệu, không được đổi tên kết quả thành số lần gọi hàm hay số giao dịch mà không có phép quy đổi được định nghĩa.

### 8.2. Các chỉ số Compute Engine

Compute Engine còn thống kê độc lập:

- `compute_calls`;
- `MUL`;
- `ADD`;
- `CMP`;
- `compute_total_arithmetic_ops = MUL + ADD`.

Các bộ đếm này không đồng nhất với nhóm `Compute` của profiler. Nhóm profiler dùng `OP_AND + OP_ADD`, trong khi Compute Engine theo dõi MUL/ADD/CMP ở tầng tính toán. Vì vậy, hai nhóm số liệu cần được trình bày riêng, không cộng chồng hoặc thay thế cho nhau.

### 8.3. Bảng kết quả profiler

Số liệu của lần chạy 10.000 ảnh, 10.002 tick, cấu hình gốc (`configs/default.json`), lấy từ `results/mnist_trained_eval_10000/summary.csv`. Chạy lại bằng lệnh ở Phụ lục A cho đúng các số này.

| Sự kiện | Số lần | Bit | MB (10^6 byte) |
|---|---:|---:|---:|
| SRAM_READ | 28.165.632 | 10.364.952.576 | 1.295,6 |
| SCHED_READ | 110.022 | 28.165.632 | 3,5 |
| SRAM_WRITE | 28.165.632 | 10.364.952.576 | 1.295,6 |
| SCHED_WRITE | 2.960.325 | 2.960.325 | 0,4 |
| SCHED_CLEAR | 110.022 | 28.165.632 | 3,5 |
| OP_AND | 28.165.632 | 7.210.401.792 | 901,3 |
| OP_ADD | 238.585.660 | 2.147.270.940 | 268,4 |
| PKT_SEND | 3.572.129 | 107.163.870 | 13,4 |
| PKT_HOP | 6.579.672 | 197.390.160 | 24,7 |
| PKT_DELIVER | 3.572.129 | 107.163.870 | 13,4 |

| Nhóm | Số lần | Bit | Tỉ lệ theo bit |
|---|---:|---:|---:|
| Load | 28.275.654 | 10.393.118.208 | 34,0% |
| Store | 31.235.979 | 10.396.078.533 | 34,0% |
| Compute | 266.751.292 | 9.357.672.732 | 30,6% |
| Truyền thông | 13.723.930 | 411.717.900 | 1,3% |

Tự kiểm: SRAM_READ = 10.002 tick × 11 core × 256 dòng = 28.165.632 lần, mỗi lần 368 bit.

MUL/ADD/CMP của Compute Engine thuộc bản TeaLayer dạng ma trận, không nằm trong lần chạy simulator. Theo công thức trong `src/compute_wrapper.c`, một ảnh qua config 1 (batch 1, có bias) cần 259.072 MUL, 130.042 ADD và 259.578 CMP. RANC không có phép nhân: trọng số chỉ được cộng khi axon có spike và có kết nối, nên trung bình một ảnh chỉ cần khoảng 23.900 phép cộng ở cấu hình gốc.

### 8.4. Nhận xét

- Đọc và ghi CSRAM chiếm phần lớn lưu lượng vì cấu hình gốc đọc rồi ghi lại cả dòng 368 bit của mọi neuron ở mọi tick, kể cả 6 core trống và các dòng không dùng.
- Truyền thông trên NoC nhỏ vì mỗi packet chỉ 30 bit.
- MUL/ADD/CMP và nhóm Compute của profiler mô tả hai cách cài đặt khác nhau, không cộng vào nhau.
- Số packet và số tick không phải thời gian chạy của phần cứng.

## 9. Thí nghiệm kiến trúc

### 9.1. Thiết lập

Crossbar của mỗi core được cắt thành tile `tile_neurons` × `tile_axons`; `num_compute_units` neuron trong tile được tính cùng lúc (`src/tile_engine.c`). Workload cố định: model đã huấn luyện, 100 ảnh đầu của tập test, `row_scan = used`. Mọi cấu hình cho output giống cấu hình gốc từng byte.

Mô hình chu kỳ: 1 chu kỳ mỗi dòng đọc, 1 chu kỳ mỗi axon trên mỗi compute unit, 1 chu kỳ mỗi dòng ghi, 2 chu kỳ điều khiển mỗi tick; các core chạy song song nên mỗi tick tính theo core chậm nhất. Với cấu hình gốc mô hình cho 66.050 chu kỳ mỗi tick, trùng công thức 2.4 của luận văn RANC.

### 9.2. E1: số compute unit (tile 32 × 32)

| Compute unit | 1 | 2 | 4 | 8 | 16 | 32 |
|---|---:|---:|---:|---:|---:|---:|
| Chu kỳ / tick | 66.252 | 34.252 | 18.380 | 10.444 | 6.348 | 4.300 |
| Nhanh hơn | 1,00 | 1,93 | 3,60 | 6,34 | 10,44 | 15,41 |

![Tốc độ theo số compute unit](../results/arch/cu_speedup.svg)

Số phép toán và số bit SRAM không đổi. Tốc độ không tăng tuyến tính vì load và store vẫn tuần tự: ở core lớn nhất, 2.252 chu kỳ mỗi tick là phần cố định.

### 9.3. E2: kích thước tile (1 compute unit)

| Tile | Load = compute call | Store call | Chu kỳ / tick | KB đọc, `active` | Chu kỳ / tick, `active` |
|---|---:|---:|---:|---:|---:|
| 8 × 8 | 208.896 | 6.528 | 72.252 | 1.786 | 44.010 |
| 16 × 16 | 52.224 | 3.264 | 68.252 | 1.962 | 40.074 |
| 32 × 32 | 13.056 | 1.632 | 66.252 | 2.118 | 38.092 |
| 64 × 64 | 3.264 | 816 | 65.252 | 2.147 | 37.099 |
| 128 × 128 | 1.224 | 612 | 64.752 | 2.204 | 36.603 |
| 256 × 256 | 510 | 510 | 64.502 | 2.295 | 36.355 |

Ba cột đầu là `axon_scan = all`; ở chế độ này mọi tile đều đọc 2.319 KB.

![Số lần gọi theo tile](../results/arch/tile_calls.svg)

![Bit đọc SRAM theo tile](../results/arch/tile_bits.svg)

Khi xét mọi axon, tile chỉ đổi cách chia công việc: tile nhỏ cần nhiều lần gọi và nhiều chu kỳ hơn, tổng dữ liệu không đổi. Khi bỏ qua tile không có spike (`axon_scan = active`), tile 8 × 8 đọc ít hơn 23% còn tile 256 × 256 chỉ ít hơn 1%. Tile lớn cũng cần bộ đệm lớn: khoảng 576 byte với 32 × 32 và 11.776 byte, bằng cả CSRAM của core, với 256 × 256.

### 9.4. Kết hợp trên 10.000 ảnh

Cấu hình tile 32 × 32, 8 compute unit, `row_scan = used`, `axon_scan = active`, `writeback = potential`, so với cấu hình gốc:

| Chỉ số | Gốc | Kết hợp | Giảm |
|---|---:|---:|---:|
| Chu kỳ mô phỏng | 660.632.100 | 67.911.676 | 9,7 lần |
| Bit đọc + ghi SRAM | 20.729.905.152 | 1.759.988.148 | 11,8 lần |
| Accuracy | 92,19% | 92,19% | output giống từng byte |

Cấu hình này là cấu hình nhanh nhất trong ngân sách tối đa 8 compute unit và 1 KB bộ đệm tile mỗi core (giả định của nhóm), chọn từ 264 cấu hình quét chéo. Nếu không giới hạn phần cứng, 32 compute unit luôn nhanh hơn. Số liệu: `results/combo/`.

![Chu kỳ và lưu lượng SRAM của các cấu hình](../results/combo/pareto.svg)

## 10. Hạn chế và hướng phát triển

### 10.1. Hạn chế

1. Đây là mô phỏng phần mềm, chưa phải triển khai RTL hoặc đo đạc trên chip vật lý.
2. Chu kỳ ở mục 9 là mô hình: load, compute, store nối tiếp, không pipeline, không tính trễ và tắc nghẽn của NoC.
3. Accuracy phụ thuộc vào model và tập dữ liệu; các số ở đây chỉ cho model config 1 trong `mnist_output/`.
4. Thí nghiệm E1/E2 chạy trên 100 ảnh; chỉ cấu hình kết hợp ở mục 9.4 được chạy trên đủ 10.000 ảnh.

### 10.2. Hướng phát triển

- Thêm pipeline load/compute/store và trễ NoC vào mô hình chu kỳ.
- Quy đổi số bit và số phép toán sang năng lượng với một công nghệ cụ thể.
- Thử các cấu hình mạng khác của `mnist_sweep.py`.
- Phân tích lỗi theo từng lớp, đặc biệt các lớp 8 và 9.

## 11. Kết luận

Đề tài đã xây dựng được nền tảng mô phỏng hành vi RANC bằng C và tích hợp mô hình TeaLayer vào bài toán phân loại MNIST. Các thành phần quan trọng gồm Tensor, TeaLayer, NeuronBlock, Compute Engine, xử lý output, pooling và prediction đã được triển khai và kiểm thử trong quá trình phát triển. Các thành phần SRAM, Load/Store, Scheduler, Router và profiler được tổ chức theo phân công tích hợp của dự án.

Trên tập kiểm tra 10.000 ảnh, hệ thống đạt accuracy 92,19%, với 9.219 ảnh được phân loại đúng. Dự đoán của C trùng với Python reference trên toàn bộ 10.000 mẫu đã đối chiếu. Kết quả này cho thấy implementation C có tính nhất quán cao với kết quả tham chiếu ở mức class prediction trên workload được kiểm tra.

Số liệu profiler cho thấy bộ nhớ CSRAM là nơi tốn nhất của cấu hình gốc. Chỉ quét neuron có thật, bỏ qua vùng không có spike, chỉ ghi lại điện thế và tính 8 neuron song song giúp giảm 9,7 lần số chu kỳ mô phỏng và 11,8 lần lưu lượng SRAM, trong khi output không thay đổi.

---

## Phụ lục A. Artifact và lệnh tái lập

Các tệp kết quả cần được lưu trong repository:

```text
results/
  mnist_trained_eval_10000/
    README.md
    summary.csv
    per_core.csv
    output.txt
```

Tệp `output.txt` (khoảng 5 MB) không được commit; chạy lại bằng các lệnh sau (cách tải MNIST xem README):

```sh
make && make test
# lần chạy 10.000 ảnh ở mục 7 và 8
./build/ranc_sim --model mnist_output/mnist_config_1.json \
    --mnist data/mnist/t10k-images-idx3-ubyte --images 10000 \
    --no-events --out build/eval10k
python scripts/ref_model.py build/eval10k/output.txt
# thí nghiệm ở mục 9 -> results/arch/
python scripts/sweep_arch.py
python scripts/sweep_combo.py
```

## Phụ lục B. Quy ước diễn giải chỉ số

| Chỉ số | Ý nghĩa |
|---|---|
| Accuracy | Tỷ lệ dự đoán đúng so với ground truth |
| Prediction agreement | Tỷ lệ class prediction C trùng Python reference |
| Packet count | Số packet theo bộ đếm của lần chạy |
| Tick count | Số tick mô phỏng |
| Load/Compute/Store profiler | Nhóm sự kiện theo công thức trong mục 8.1 |
| MUL/ADD/CMP | Số phép toán do Compute Engine thống kê |

**Nguyên tắc:** mọi số liệu hiệu năng phải đi kèm nguồn, cấu hình, số lượng mẫu và đơn vị đo.
