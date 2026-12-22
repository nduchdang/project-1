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

Profiler của hệ thống có các nhóm sự kiện để tổng hợp Load, Compute và Store. Báo cáo nêu rõ công thức phân nhóm và các giới hạn diễn giải. Do chưa có bản CSV/log profiler gốc được xác minh trong bộ tài liệu tổng hợp này, báo cáo không tự điền tổng số Load/Compute/Store. Các giá trị cần được lấy trực tiếp từ artifact profiler của đúng lần chạy benchmark.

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
| Tổng số packet được ghi nhận | 1.541.670 |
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

Bộ tài liệu tổng hợp hiện tại xác nhận được công thức phân nhóm, nhưng chưa kèm log/CSV gốc đủ để xác minh tổng số của đúng lần chạy MNIST 10.000 ảnh. Vì vậy, không điền số liệu ước lượng vào bảng.

| Chỉ số | Nguồn cần lấy | Giá trị |
|---|---|---:|
| Load | `SRAM_READ + SCHED_READ` | Chờ trích xuất CSV/log |
| Compute (profiler) | `OP_AND + OP_ADD` | Chờ trích xuất CSV/log |
| Store | `SRAM_WRITE + SCHED_WRITE + SCHED_CLEAR` | Chờ trích xuất CSV/log |
| MUL | Compute Engine stats | Chờ trích xuất |
| ADD | Compute Engine stats | Chờ trích xuất |
| CMP | Compute Engine stats | Chờ trích xuất |
| SRAM read/write bytes hoặc bits | Profiler | Chờ trích xuất |

**Lưu ý:** Không sử dụng các số Load/Compute/Store từng được nêu trong bản nháp trước vì chưa tìm thấy artifact gốc xác minh chúng. Khi bổ sung số liệu, cần ghi rõ số mẫu, cấu hình, đơn vị, cách reset counter và nguồn CSV/log.

### 8.4. Nhận xét

Việc tách các bộ đếm cho phép đánh giá hệ thống ở nhiều mức:

- Load/Store phản ánh hoạt động di chuyển dữ liệu và truy cập bộ nhớ theo quy ước profiler.
- Compute profiler phản ánh nhóm thao tác logic được profiler phân loại.
- MUL/ADD/CMP phản ánh hoạt động phép toán tại Compute Engine.
- Packet và tick phản ánh hoạt động truyền thông và tiến trình mô phỏng.

Không nên dùng riêng số packet hoặc số tick để suy ra số lần Load/Store hay thời gian thực thi phần cứng.

## 9. Hạn chế và hướng phát triển

### 10.1. Hạn chế

1. Đây là mô phỏng phần mềm, chưa phải triển khai RTL hoặc đo đạc trên chip vật lý.
2. Các bộ đếm profiler phải được diễn giải theo đúng đơn vị implementation; chưa có cơ sở để chuyển mọi counter thành số lần gọi thao tác.
3. Bảng tổng Load/Compute/Store của lần chạy MNIST 10.000 ảnh cần được bổ sung từ artifact gốc.
4. Kết quả accuracy phụ thuộc vào model, cấu hình và tập dữ liệu được sử dụng; cần lưu chính xác các artifact để tái lập.
5. Cần phân biệt prediction agreement với accuracy khi đánh giá độ đúng của mô hình.

### 10.2. Hướng phát triển

- Bổ sung bảng profiler đã xác minh cho cùng lần chạy 10.000 ảnh.
- Thống nhất đơn vị và định nghĩa của Load, Compute, Store.
- Hoàn thiện benchmark sweep giữa các cấu hình compute/tile nếu nằm trong phạm vi yêu cầu.
- Bổ sung sơ đồ mapping core, neuron, axon và OutputBus.
- Chuẩn hóa script build/run và quy trình tái lập kết quả.
- Bổ sung phân tích lỗi theo từng lớp, đặc biệt các lớp 8 và 9.

## 10. Kết luận

Đề tài đã xây dựng được nền tảng mô phỏng hành vi RANC bằng C và tích hợp mô hình TeaLayer vào bài toán phân loại MNIST. Các thành phần quan trọng gồm Tensor, TeaLayer, NeuronBlock, Compute Engine, xử lý output, pooling và prediction đã được triển khai và kiểm thử trong quá trình phát triển. Các thành phần SRAM, Load/Store, Scheduler, Router và profiler được tổ chức theo phân công tích hợp của dự án.

Trên tập kiểm tra 10.000 ảnh, hệ thống đạt accuracy 92,19%, với 9.219 ảnh được phân loại đúng. Dự đoán của C trùng với Python reference trên toàn bộ 10.000 mẫu đã đối chiếu. Kết quả này cho thấy implementation C có tính nhất quán cao với kết quả tham chiếu ở mức class prediction trên workload được kiểm tra.

Để hoàn thiện đánh giá hiệu năng, cần bổ sung số liệu Load/Compute/Store lấy trực tiếp từ profiler của đúng lần chạy, kèm đơn vị và cấu hình. Sau bước xác minh đó, báo cáo có thể được chốt cùng các artifact và hướng dẫn tái lập.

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

Các lệnh build và chạy chính thức cần được sao chép từ README/script của revision được dùng để tạo kết quả. Không tự ghi lệnh giả định nếu tên executable, tham số hoặc đường dẫn ở revision hiện tại khác nhau.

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
