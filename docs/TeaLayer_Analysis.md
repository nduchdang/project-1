# TeaLayer Analysis – MNIST on RANC Architecture

**Project:** RANC C Simulator  
**Reference:** TeaLayers – TeaLayer 2.0  
**Dataset:** MNIST  
**Purpose:** Phân tích README và mã nguồn TeaLayers/RANC, xác định thuật toán forward, pooling, cấu hình MNIST và luồng conversion để làm reference triển khai mô phỏng bằng C.

---

## 1. Mục tiêu phân tích

Mục tiêu của bước này là tìm hiểu thư viện TeaLayers và ví dụ MNIST được cung cấp trong repository, từ đó xác định cách xây dựng mạng TeaNetwork, cách xử lý dữ liệu đầu vào, cấu trúc các lớp neuron và luồng chuyển đổi mô hình sang kiến trúc RANC.

Các nội dung cần đạt được:

- Hiểu mục đích và vai trò của TeaLayers.
- Phân biệt TeaLayer 1.0 và TeaLayer 2.0.
- Hiểu quy trình chuẩn bị dữ liệu MNIST.
- Phân tích cấu trúc mạng neural network trong ví dụ MNIST.
- Xác định kích thước đầu vào và đầu ra của từng tầng.
- Hiểu cách chia dữ liệu đầu vào thành bốn nhóm tương ứng với bốn core.
- Hiểu vai trò của Tea Layer, Concatenate, AdditivePooling và Softmax.
- Nắm được quy trình chuyển mô hình TensorFlow thành cấu hình RANC Simulator.
- Xác định các phép tính và chức năng cần triển khai lại bằng ngôn ngữ C.

## 2. Tổng quan về TeaLayers

TeaLayers là thư viện cung cấp các lớp mạng neuron phục vụ phương pháp TeaLearning. Theo README, TeaNetworks là các Spiking Neural Networks (SNN), được định hướng triển khai trên các kiến trúc neuromorphic có tài nguyên hạn chế như RANC và IBM TrueNorth.

### 2.1. Các phiên bản TeaLayers

README cung cấp hai phiên bản:

| Phiên bản | TensorFlow tương thích |
|---|---|
| tealayer1.0 | TensorFlow 1.x |
| tealayer2.0 | TensorFlow 2.x |

Ví dụ MNIST trong README sử dụng:

```python
from tealayer2 import Tea, AdditivePooling
```

Do đó, TeaLayer 2.0 được chọn làm phiên bản tham chiếu cho quá trình phân tích.

### 2.2. Vai trò của TeaLayers trong dự án

TeaLayers được sử dụng để xây dựng và huấn luyện mạng neural network bằng Python/TensorFlow.

Trong dự án RANC C Simulator, TeaLayers đóng vai trò là mô hình tham chiếu để xác định:

- Cấu trúc mạng.
- Số lượng neuron/unit.
- Kích thước dữ liệu giữa các tầng.
- Cách xử lý đầu vào và đầu ra.
- Các phép toán cần tái hiện trong chương trình C.

Cần phân biệt giữa mô hình TeaLayer và kiến trúc RANC:

- TeaLayer mô tả các lớp và hành vi xử lý của mạng.
- RANC mô tả kiến trúc phần cứng neuromorphic, bao gồm các khối xử lý, bộ nhớ và cơ chế truyền packet.
- C Simulator cần kết hợp hành vi tính toán của mạng với các khối kiến trúc được lựa chọn để mô phỏng.

## 3. Phân tích dữ liệu MNIST

### 3.1. Đặc điểm dữ liệu

MNIST là bộ dữ liệu ảnh chữ số viết tay từ 0 đến 9.

Mỗi ảnh có kích thước: 28 x 28 = 784 pixels

Dữ liệu gồm:

- X_train: ảnh dùng để huấn luyện.
- y_train: nhãn tương ứng với ảnh huấn luyện.
- X_test: ảnh dùng để kiểm tra.
- y_test: nhãn tương ứng với ảnh kiểm tra.

Mỗi pixel ban đầu có giá trị trong khoảng 0 đến 255.

### 3.2. Chuẩn hóa dữ liệu

README sử dụng:

```python
X_train = X_train.astype('float32')
X_test = X_test.astype('float32')

X_train /= 255
X_test /= 255
```

Công thức chuẩn hóa: x' = x/255

Sau chuẩn hóa: x' trong khoảng [0,1]

Mục đích là đưa giá trị pixel về một khoảng thống nhất trước khi đưa vào mạng.

**Yêu cầu đối với C:** cần xác minh cách TeaLayer tiếp tục xử lý giá trị đầu vào sau chuẩn hóa, đặc biệt là quy tắc lượng tử hóa hoặc chuyển đổi sang giá trị nhị phân nếu có. Không được mặc định rằng đầu vào C luôn giữ nguyên dạng float trong khoảng [0,1].

### 3.3. Chuyển nhãn sang One-hot Encoding

README sử dụng:

```python
y_train = to_categorical(y_train, 10)
y_test = to_categorical(y_test, 10)
```

Do MNIST có 10 lớp, mỗi nhãn được biểu diễn thành vector 10 phần tử.

Ví dụ:

Nhãn 3: [0,0,0,1,0,0,0,0,0,0]

One-hot encoding phục vụ quá trình huấn luyện với categorical crossentropy.

Trong C simulator chỉ thực hiện inference, nhãn thực tế có thể được lưu dưới dạng số nguyên từ 0 đến 9 để tính accuracy.

## 4. Phân tích kiến trúc mạng MNIST

### 4.1. Tổng quan kiến trúc

Mô hình MNIST trong README có cấu trúc:

```text
MNIST Image (28x28)
        |
        v
      Flatten
        |
        v
   784 input values
        |
        v
  Partition into 4 groups
        |
        +-----------------------------+
        |              |              |
        v              v              v
      Core 0         Core 1         Core 2         Core 3
        |              |              |              |
        v              v              v              v
    Tea(64)         Tea(64)         Tea(64)         Tea(64)
        |              |              |              |
        +--------------+--------------+--------------+
                               |
                               v
                         Concatenate
                               |
                               v
                          256 values
                               |
                               v
                           Tea(250)
                               |
                               v
                       AdditivePooling(10)
                               |
                               v
                            Softmax
                               |
                               v
                         10 predictions
```

Mô hình có bốn Tea Layer ở tầng đầu tiên và một Tea Layer ở tầng thứ hai.

### 4.2. Input Layer và Flatten

Khai báo đầu vào:

```python
inputs = Input(shape=(28,28,1))
```

Kích thước đầu vào là:

\[
28 \times 28 \times 1 = 784
\]

Sau đó:

```python
flattened_inputs = Flatten()(inputs)
```

Flatten chuyển ảnh từ dạng ma trận 28 × 28 thành vector 784 phần tử.

Việc giữ đúng thứ tự pixel sau Flatten rất quan trọng vì thứ tự này ảnh hưởng trực tiếp đến cách ánh xạ dữ liệu vào các axon.

### 4.3. Chia dữ liệu thành bốn core

README sử dụng:

```python
core0 = Lambda(lambda x : x[:, :256])(flattened_inputs)
core1 = Lambda(lambda x : x[:, 176:432])(flattened_inputs)
core2 = Lambda(lambda x : x[:, 352:608])(flattened_inputs)
core3 = Lambda(lambda x : x[:, 528:])(flattened_inputs)
```

Mỗi core nhận 256 phần tử.

| Core | Khoảng chỉ số | Số phần tử |
|---|---|---:|
| Core 0 | 0–255 | 256 |
| Core 1 | 176–431 | 256 |
| Core 2 | 352–607 | 256 |
| Core 3 | 528–783 | 256 |

Tổng số phần tử được đưa vào bốn core:

\[
4 \times 256 = 1024
\]

Tuy nhiên, ảnh gốc chỉ có 784 pixel. Sự khác biệt xuất hiện do các nhóm đầu vào có phần tử chồng lấn.

README chú thích rằng mỗi core xử lý một vùng 16 × 16 của ảnh và các vùng được dịch chuyển với stride 12.

Cần lưu ý rằng code thực tế đang cắt các đoạn liên tiếp của vector Flatten. Việc cắt các đoạn liên tiếp này không mặc nhiên tương đương với lấy bốn vùng hình vuông 16 × 16 trên ảnh 2D.

**Điểm cần xác minh:** cần kiểm tra ý đồ phân vùng của tác giả và xác định có phải comment mô tả chưa chính xác so với code hay không.

Trong quá trình triển khai C, trước mắt phải bảo toàn chính xác các khoảng chỉ số được sử dụng trong ví dụ tham chiếu, trừ khi có bằng chứng từ mã nguồn hoặc cấu hình khác cho thấy cần thay đổi.

### 4.4. Tea Layer thứ nhất

README khai báo:

```python
core0 = Tea(units=64, name='tea_1_1')(core0)
core1 = Tea(units=64, name='tea_1_2')(core1)
core2 = Tea(units=64, name='tea_1_3')(core2)
core3 = Tea(units=64, name='tea_1_4')(core3)
```

Mỗi Tea Layer có:

- 256 giá trị đầu vào.
- 64 units đầu ra.

| Tea Layer | Input | Output |
|---|---:|---:|
| tea_1_1 | 256 | 64 |
| tea_1_2 | 256 | 64 |
| tea_1_3 | 256 | 64 |
| tea_1_4 | 256 | 64 |

Tổng số đầu ra:

\[
4 \times 64 = 256
\]

Các lớp được khai báo riêng biệt với tên khác nhau. Cần kiểm tra mã nguồn để xác định chính xác cách lưu trữ và sử dụng trọng số, connection và các tham số của từng lớp.

### 4.5. Concatenate

Code:

```python
network = concatenate([core0, core1, core2, core3])
```

Concatenate nối đầu ra của bốn Tea Layer thành một vector.

\[
64+64+64+64=256
\]

Thứ tự nối:

```text
network[0..63]     = core0
network[64..127]   = core1
network[128..191]  = core2
network[192..255]  = core3
```

Cần bảo toàn thứ tự nối này khi triển khai bằng C.

### 4.6. Tea Layer thứ hai

Code:

```python
network = Tea(units=250, name='tea_2')(network)
```

Tea Layer thứ hai nhận 256 giá trị đầu vào và tạo ra 250 units đầu ra.

\[
256 \rightarrow 250
\]

Đây là tầng xử lý tiếp theo sau khi kết quả của bốn core được ghép lại.

Cần đọc mã nguồn `tea.py` để xác định chính xác cách tính toán của từng unit.

### 4.7. AdditivePooling

Code:

```python
network = AdditivePooling(10)(network)
```

Đầu vào có 250 giá trị và đầu ra có 10 class scores.

\[
250 \rightarrow 10
\]

Mục đích là tổng hợp các đầu ra neuron thành 10 giá trị đại diện cho 10 lớp chữ số MNIST.

Cần đọc `additivepooling.py` để xác định:

- Cách phân nhóm 250 units.
- Chỉ số neuron thuộc từng nhóm.
- Cách cộng các đầu ra.
- Cách xử lý khi số lượng units không chia hết cho số lớp, nếu trường hợp đó xảy ra.

Không được tự giả định quy tắc nhóm neuron khi chưa kiểm tra mã nguồn.

### 4.8. Softmax

Code:

```python
predictions = Activation('softmax')(network)
```

Softmax chuyển 10 class scores thành vector xác suất:

\[
P_i = \frac{e^{z_i}}{\sum_{j=0}^{9}e^{z_j}}
\]

Tổng các xác suất bằng 1.

Lớp có xác suất lớn nhất được chọn làm kết quả dự đoán:

\[
prediction = \operatorname{argmax}(P_i)
\]

Nếu chỉ cần phân loại, có thể dùng argmax trực tiếp trên class scores trước Softmax vì Softmax bảo toàn thứ tự lớn nhỏ.

Nếu cần đối chiếu xác suất với TensorFlow thì phải tính Softmax.

## 5. Bảng tổng hợp kích thước Tensor

| Thành phần | Input | Output |
|---|---:|---:|
| MNIST Image | 28 × 28 × 1 | 784 |
| Flatten | 784 | 784 |
| Core 0 – Tea | 256 | 64 |
| Core 1 – Tea | 256 | 64 |
| Core 2 – Tea | 256 | 64 |
| Core 3 – Tea | 256 | 64 |
| Concatenate | 4 × 64 | 256 |
| Tea Layer 2 | 256 | 250 |
| AdditivePooling | 250 | 10 |
| Softmax | 10 | 10 |

Tổng số units được khai báo trong các Tea Layer:

\[
4 \times 64 + 250 = 506
\]

Lưu ý: con số 506 là tổng số units đầu ra được khai báo trong các Tea Layer, không phải số phép tính hay số neuron vật lý thực tế của toàn bộ kiến trúc RANC.

## 6. Huấn luyện và đánh giá mô hình

### 6.1. Compile

README sử dụng:

```python
model.compile(
    loss='categorical_crossentropy',
    optimizer=Adam(),
    metrics=['accuracy']
)
```

Các thành phần:

- Loss: categorical crossentropy.
- Optimizer: Adam.
- Metric: accuracy.

Loss được sử dụng để đánh giá sai số giữa dự đoán và nhãn mục tiêu. Adam cập nhật trọng số trong quá trình training.

### 6.2. Training

```python
model.fit(
    X_train,
    y_train,
    batch_size=128,
    epochs=10,
    verbose=1,
    validation_split=0.2
)
```

Ý nghĩa:

| Tham số | Giá trị | Chức năng |
|---|---:|---|
| batch_size | 128 | Số mẫu trong mỗi batch |
| epochs | 10 | Số lần duyệt tập training |
| verbose | 1 | Hiển thị tiến trình |
| validation_split | 0.2 | Dành 20% dữ liệu training cho validation |

### 6.3. Evaluation

```python
score = model.evaluate(X_test, y_test, verbose=0)
```

Kết quả gồm:

- Test Loss.
- Test Accuracy.

Đây là kết quả đánh giá mô hình trên tập test.

**Phạm vi dự án C:** cần xác định rõ có chỉ mô phỏng inference với trọng số đã huấn luyện hay triển khai cả training. Nếu chỉ mô phỏng inference, cần xuất các tham số mô hình từ Python và nạp chúng vào chương trình C.

## 7. Chuyển đổi mô hình sang RANC Simulator

### 7.1. Các thư viện sử dụng

Import thực tế trong `mnist_sweep.py` (nằm bên trong `train_model()`):

```python
from rancutils.teaconversion import create_cores, create_packets, Packet
from rancutils.output_bus import OutputBus
from rancutils.serialization import save
```

`Packet` được import nhưng không được gọi trực tiếp trong `mnist_sweep.py`; `create_packets()` tạo các Packet ở bên trong converter.

Vai trò:

| Thành phần | Chức năng |
|---|---|
| create_cores | Chuyển mô hình thành cấu trúc core |
| create_packets | Tạo packet đầu vào |
| `OutputBus` | Lưu tọa độ OutputBus và tổng số output cần cấu hình |
| `save` (có thể alias thành `sim_save` trong file khác) | Serialize cấu hình thành JSON |

### 7.2. Tạo core

```python
cores_sim = create_cores(model, 2, neuron_reset_type=0)
```

Hàm nhận mô hình TensorFlow và các tham số cấu hình để tạo cấu trúc core phục vụ simulator.

README ghi chú:

```python
neuron_reset_type=0
```

tương ứng với absolute/hard reset.

Theo `teaconversion.py`, tham số `2` là `num_layers`: số stage Tea được converter nhóm. Với Config 1, converter tạo 4 Core ở stage đầu và 1 Core ở stage sau, tổng cộng 5 Core objects. `neuron_reset_type=0` được source comment ghi là absolute/hard reset và được gán vào `Neuron.reset_mode`. Xem Section 16 để biết cách grouping, tọa độ và ánh xạ neuron.

### 7.3. Chuẩn bị dữ liệu test

```python
x_test_flat = x_test.reshape((10000, 784))
```

Chuyển ảnh test về dạng vector:

\[
10000 \times 784
\]

Cần thống nhất tên biến `X_test` và `x_test` trong chương trình thực tế vì Python phân biệt chữ hoa và chữ thường.

### 7.4. Chia dữ liệu test thành bốn nhóm

```python
partitioned_packets = []

partitioned_packets.append(x_test_flat[:num_test_samples, :256])
partitioned_packets.append(x_test_flat[:num_test_samples, 176:432])
partitioned_packets.append(x_test_flat[:num_test_samples, 352:608])
partitioned_packets.append(x_test_flat[:num_test_samples, 528:])
```

Nếu số mẫu test là N, mỗi nhóm có kích thước:

\[
N \times 256
\]

Cách chia này phải tương ứng với cách chia input trong mô hình TensorFlow.

### 7.5. Tạo packet

```python
packets_sim = create_packets(partitioned_packets)
```

Dữ liệu đã phân vùng được chuyển thành danh sách Packet thưa. Theo `teaconversion.py`, chỉ pixel có `np.round(pixel) == 1` mới tạo Packet; destination mặc định là tọa độ input Core `(core_index, 0)`, `destination_axon` là vị trí pixel trong slice và `destination_tick=0`. Mỗi danh sách ở `packets_sim[sample_index]` gom packet của cùng một ảnh từ tất cả input groups. Cấu trúc Packet chi tiết nằm ở Section 17. Logic scheduler/router tiêu thụ Packet thuộc tầng simulator/hardware và cần đọc riêng nếu mô phỏng end-to-end.

### 7.6. Khai báo OutputBus

```python
output_bus_sim = OutputBus((0, 2), num_outputs=250)
```

`OutputBus` lưu tọa độ đích `(0,2)` và `num_outputs=250`, khớp với 250 neuron của Tea Layer cuối trước AdditivePooling. `output_bus.py` chỉ định nghĩa hai thuộc tính này và kiểm tra tọa độ có đúng 2 phần tử; class không tự đọc hoặc cộng spike. Theo converter, neuron của Core cuối dùng relative destination offset để gửi về tọa độ OutputBus tuyệt đối `(0,2)`. Xem Sections 16–18.

### 7.7. Lưu cấu hình JSON

```python
save(
    "mnist_config.json",
    cores_sim,
    packets_sim,
    output_bus_sim,
    indent=2
)
```

File `mnist_config.json` có ba key cấp cao nhất: `packets`, `output_bus`, `cores`. `serialization.save()` serialize các object Python thành JSON; nó không chạy simulator. Cấu trúc từng object được mô tả ở Section 17.

Luồng chuyển đổi:

```text
TensorFlow Model
       |
       v
   create_cores()
       |
       v
  RANC Core Config

MNIST Test Images
       |
       v
  Partition Inputs
       |
       v
  create_packets()
       |
       v
  RANC Input Packets

Core Config + Packets + OutputBus
       |
       v
  mnist_config.json
       |
       v
  RANC Simulator
```

## 8. So sánh kết quả TensorFlow và RANC Simulator

### 8.1. Lưu kết quả TensorFlow

`mnist_sweep.py` sử dụng:

```python
np.save(f"{save_dest}/mnist_config_{config_num}_tf_preds.txt", test_predictions)
np.save(f"{save_dest}/mnist_config_{config_num}_correct_preds.txt", y_test)
```

Trong đó:

- `test_predictions`: đầu ra dự đoán của TensorFlow.
- `y_test`: nhãn thực tế của MNIST.

Cần bảo đảm `test_predictions` đã được tạo trước đó bằng `model.predict(X_test)`.

Lưu ý: `np.save()` có thể tự thêm phần mở rộng `.npy` nếu tên file không kết thúc bằng `.npy`.

### 8.2. Thu thập kết quả simulator

```python
simulator_output = collect_classifications_from_simulator(
    "simulator_output.txt",
    num_classes=10
)
```

Trong `software/rancutils/rancutils/simulator.py`, `collect_classifications_from_simulator()` gọi `collect_votes_from_simulator()` để cộng token spike theo stride 10, rồi argmax để lấy class index. Nếu đồng điểm, code chọn class index đầu tiên (nhỏ nhất). OutputBus object không tự thực hiện bước này.

### 8.3. Chuyển TensorFlow output thành class index

TensorFlow trả về 10 giá trị cho mỗi ảnh.

Sử dụng argmax để tìm lớp có giá trị lớn nhất:

\[
prediction=\operatorname{argmax}(output)
\]

Nếu nhiều lớp có cùng giá trị lớn nhất, ví dụ code README chọn chỉ số đầu tiên.

Trong C, có thể triển khai:

```c
int argmax(const float *values, int n)
{
    int best_index = 0;

    for (int i = 1; i < n; i++)
    {
        if (values[i] > values[best_index])
        {
            best_index = i;
        }
    }

    return best_index;
}
```

### 8.4. Kiểm tra tính nhất quán

So sánh:

```text
TensorFlow predictions
          |
          v
RANC Simulator predictions
```

Nếu mọi phần tử đều giống nhau, hai hệ thống đưa ra cùng class prediction cho các mẫu được kiểm tra.

Nếu có sai khác, cần ghi lại:

- Index của mẫu bị sai khác.
- Kết quả TensorFlow.
- Kết quả RANC.
- Nhãn thực tế.

Các nguyên nhân cần xem xét:

1. Trọng số hoặc connection không chính xác.
2. Thứ tự input bị thay đổi.
3. Cách tính toán của Tea Layer chưa đúng.
4. Quy tắc reset neuron khác nhau.
5. Cách tổng hợp AdditivePooling sai.
6. Packet bị định tuyến sai.
7. Cấu hình tọa độ OutputBus, đường đi của spike hoặc định dạng output log không đúng (OutputBus class không tự thu thập spike).
8. Quy tắc argmax khi hòa điểm không thống nhất.

### 8.5. Các chỉ số cần thu thập trong C Simulator

Để đánh giá mô phỏng, nên lưu:

| Chỉ số | Ý nghĩa |
|---|---|
| TensorFlow prediction | Kết quả tham chiếu |
| C Simulator prediction | Kết quả của chương trình C |
| Ground truth | Nhãn thực tế |
| Number of mismatches | Số dự đoán khác nhau |
| Mismatch indices | Vị trí các mẫu sai khác |
| C Simulator accuracy | Tỷ lệ dự đoán đúng của C |
| Prediction agreement | Tỷ lệ dự đoán C trùng TensorFlow |

Hai chỉ số cần phân biệt:

\[
Accuracy =
\frac{\text{Số dự đoán đúng}}{\text{Tổng số mẫu}}
\times 100\%
\]

\[
Agreement =
\frac{\text{Số dự đoán C trùng TensorFlow}}
{\text{Tổng số mẫu}}
\times 100\%
\]

Accuracy đo độ chính xác so với nhãn thực tế. Agreement đo mức độ tương đồng giữa hai hệ thống.

## 9. Kết quả xác minh mã nguồn

Các file trong snapshot repository đã được mở và đối chiếu trực tiếp:

| File | Đường dẫn trong repository | Kết quả |
|---|---|---|
| TeaLayer | `software/tealayers/tealayer2.0/tealayer2/tea.py` | Đã xác định đầy đủ build, parameters, forward, training/inference |
| AdditivePooling | `software/tealayers/tealayer2.0/tealayer2/additivepooling.py` | Đã xác định cách cộng theo tick và nhóm neuron theo class |
| MNIST | `software/mnist/mnist_sweep.py` | Đã xác định cả 5 cấu hình, train/evaluate/predict và export simulator config |
| Converter | `software/rancutils/rancutils/teaconversion.py` | Đã xác định cách nhóm TeaLayer, tạo Core, Neuron và Packet |
| OutputBus | `software/rancutils/rancutils/output_bus.py` | Đã xác định chính xác hai thuộc tính `coordinates`, `num_outputs` |
| Serialization | `software/rancutils/rancutils/serialization.py` | Đã xác định cấu trúc JSON và cách serialize object |
| Simulator helpers | `software/rancutils/rancutils/simulator.py` | Đã xác định cách đọc output, cộng vote và chọn class |
| Data classes | `core.py`, `neuron.py`, `packet.py` trong `software/rancutils/rancutils/` | Đã xác định các trường dữ liệu của Core, Neuron và Packet |

Các kết luận chi tiết được trình bày trong Sections 13–19 bên dưới. Những câu “cần xác minh” ở các phần trước được thay bằng kết quả thực tế ở phần bổ sung này.

### 9.1. Các kết luận quan trọng đã xác nhận

1. `create_cores(model, 2, ...)`: số `2` là `num_layers` — số stage/lớp Tea theo quy ước đặt tên — không phải số Core. Với MNIST Config 1, converter tạo 5 Core objects: 4 Core ở stage 1 và 1 Core ở stage 2.
2. `OutputBus` không tự đọc hay cộng spike. Class này chỉ lưu `coordinates` và `num_outputs`, đồng thời kiểm tra tọa độ có đúng 2 phần tử.
3. `create_packets()` nhận danh sách mảng theo dạng `[input_group][sample][axon]`; mỗi giá trị đầu vào được round, chỉ giá trị round thành 1 mới tạo Packet.
4. `create_cores()` lấy trainable `connections` và `bias` từ model. Static weight tensor của Keras không được copy trực tiếp vào `Core.connections`; converter dùng pattern `Core.axons` và tham số `Neuron.weights` riêng.
5. `AdditivePooling` nhóm neuron theo stride `num_classes`: class 0 lấy neuron 0, C, 2C,...; class 1 lấy neuron 1, C+1,...
6. MNIST Config 2 dùng các cửa sổ input bắt đầu tại `82*i`, dài 128; cửa sổ cuối dừng ở chỉ số 701, do đó các pixel 702–783 không được dùng trong cấu hình này.

## 10. Định hướng triển khai bằng C

Từ README, có thể xác định các module chức năng ban đầu cho C Simulator:

| Module | Nhiệm vụ |
|---|---|
| `mnist.c` | Đọc và chuẩn bị dữ liệu MNIST |
| `tensor.c` | Quản lý tensor và vector |
| `t_layer.c` | Triển khai hành vi Tea Layer |
| `additive_pooling.c` | Tổng hợp đầu ra thành 10 class scores |
| `neuron_block.c` | Mô phỏng xử lý neuron |
| `compute_engine.c` | Điều phối và thực hiện tính toán |
| `core_sram.c` | Quản lý dữ liệu trong Core SRAM |
| `load_engine.c` | Nạp dữ liệu vào vùng xử lý |
| `write_engine.c` | Ghi dữ liệu đầu ra |
| `packet_scheduler.c` | Lập lịch xử lý packet |
| `packet_router.c` | Định tuyến packet |
| `profiler.c` | Thu thập các chỉ số hiệu năng |
| `main.c` | Điều phối toàn bộ chương trình |

Đây là định hướng phân chia module, không phải khẳng định rằng mọi module đều phải được triển khai đầy đủ ngay ở giai đoạn phân tích README.

### 10.1. Luồng xử lý dự kiến trong C

```text
Load MNIST
    |
    v
Normalize Input
    |
    v
Flatten Image
    |
    v
Partition into 4 Core Inputs
    |
    v
Load Input into Core SRAM
    |
    v
Tea Layer 1
    |
    v
Concatenate Outputs
    |
    v
Tea Layer 2
    |
    v
AdditivePooling
    |
    v
Class Prediction
    |
    v
Collect Results
    |
    v
Compare with Reference
```

### 10.2. Định hướng profiling

Dự án cần thu thập các chỉ số để đánh giá hoạt động của kiến trúc mô phỏng.

Các chỉ số dự kiến:

- Số lần gọi Load.
- Số lần gọi Compute.
- Số lần gọi Store.
- Số phép toán.
- Số lần gọi hàm tính toán.
- Số byte đọc SRAM.
- Số byte ghi SRAM.
- Kích thước tensor/tile được nạp.
- Kích thước tensor/tile được tính toán.
- Kích thước dữ liệu đầu ra được ghi.
- Thời gian xử lý của từng công đoạn nếu có cơ chế đo phù hợp.

Nếu phạm vi mô phỏng không bao gồm DRAM và Cache/Buffer, cần ghi rõ đây là mô hình tập trung vào Core SRAM. Không được báo cáo số byte DRAM hoặc cache hit/miss khi các khối đó không được mô phỏng.

## 11. Các điểm cần chú ý và giới hạn đã xác định trong source

| Vấn đề | Kết luận từ mã nguồn |
|---|---|
| Phân vùng input Config 1 | Code thực tế cắt các đoạn liên tiếp của vector Flatten. Không phải thao tác crop trực tiếp 4 patch 2D 16×16. Phải giữ đúng slice nếu muốn khớp Python reference. |
| Config 2 và 3 | Tám slice có start `0,82,...,574`, mỗi slice dài 128; chỉ số cuối cùng được dùng là 701. |
| `create_cores(model, 2/3, ...)` | `2` hoặc `3` là số stage Tea được converter nhóm, không phải số Core. |
| `OutputBus((x,y), ...)` | `(x,y)` là tọa độ OutputBus đích. `Neuron.destination_core_offset` được converter tính dưới dạng offset tương đối để đi đến tọa độ đó. |
| Static weights | `teaconversion.py` không lấy trực tiếp mảng Keras `static_weights`; nó tạo `Core.axons` và `Neuron.weights` theo pattern riêng. Phải kiểm tra semantics trong simulator/hardware nếu muốn chứng minh tương đương từng bit. |
| Bias | Converter round bias và đặt vào trường `Neuron.leak`. Đây là ánh xạ đúng theo source converter; ý nghĩa vật lý của `leak` cần đọc logic neuron của simulator/hardware trước khi đổi tên trong C. |
| AdditivePooling | Method tên `computer_output_shape` bị sai chính tả so với hook Keras `compute_output_shape`. Không dựa vào method này để suy luận shape runtime. |
| `constrain_after_train` | Có trong constructor Tea nhưng không được đọc trong `call()`. Không tự thêm hành vi dựa trên tên flag. |
| `np.save(... .txt, ...)` | Vì tên truyền vào kết thúc bằng `.txt` thay vì `.npy`, NumPy thường tạo file có hậu tố `.txt.npy`. |
| `x_test_flat.reshape((10000,784))` | Code hard-code 10.000 test images, phù hợp MNIST chuẩn nhưng không linh hoạt với tập test khác kích thước. |
| `Core.axons` | Dùng `[0,1] * int(input_width/2)`. Cách này tạo đúng độ dài với các input width chẵn đang dùng trong MNIST; nếu input width lẻ sẽ thiếu một phần tử. |
| `create_cores` | Dựa vào tên weight/layer để suy ra stage; cần giữ quy ước tên `tea_<stage>_<branch>`/`tea_<stage>` nếu dùng converter này. |
| `create_cores` khi không có bias | Code ghép connections với biases bằng `zip`; converter hiện tại giả định các Tea layer có bias (mặc định Tea `use_bias=True`). |
| `serialization.load()` | Hàm load tái tạo packets và cores; code hiện tại không có `parse_output_bus()` để dựng lại OutputBus object. |

## 12. Kết luận cập nhật

Đã hoàn thành không chỉ bước đọc README mà còn kiểm tra các file triển khai Python liên quan trong snapshot RANC được cung cấp. Các phần hành vi TeaLayer, AdditivePooling, MNIST configuration, conversion sang Core/Neuron/Packet và serialization đã được làm rõ ở Sections 13–19.

Các điểm nền tảng đã được xác nhận:

- MNIST input được chuyển thành vector 784 phần tử sau Flatten và chuẩn hóa float32 về `[0,1]`.
- TeaLayer mặc định round input, round connection, clip connection về `[0,1]`, nhân connection với static weight, dot product và cộng bias đã round.
- Training dùng activation (mặc định sigmoid); inference dùng threshold `pre_activation >= 0` để tạo binary output.
- AdditivePooling cộng theo tick nếu input có rank từ 3 trở lên, sau đó nhóm neuron theo thứ tự xen kẽ class và sum theo nhóm.
- MNIST có 5 cấu hình; tất cả đều dùng `AdditivePooling(10)` và Softmax trong model TensorFlow.
- `create_cores` nhóm các TeaLayer thành stage rồi tạo nhiều Core objects; `num_layers` là số stage, không phải số Core.
- `create_packets` chuyển các pixel có round thành 1 thành Packet thưa (sparse packets).
- `OutputBus` là metadata vị trí/số output; phần đọc file output và cộng vote nằm trong `simulator.py`.
- `serialization.save` ghi `packets`, `output_bus`, `cores` thành JSON.

**Trạng thái:** Đã hoàn thành phân tích source Python phục vụ làm reference cho phần triển khai C. Các giới hạn hoặc điểm cần kiểm chứng sâu hơn ở simulator/hardware được ghi rõ, không suy diễn thành hành vi đã xác nhận.

---

## 13. Phân tích chi tiết `tea.py` – hành vi TeaLayer

**Source:** `software/tealayers/tealayer2.0/tealayer2/tea.py`.

### 13.1. Các tham số khởi tạo

Constructor của Tea có các tham số:

| Tham số | Mặc định | Ý nghĩa thực tế |
|---|---|---|
| `units` | Bắt buộc | Số neuron đầu ra của layer |
| `activation` | `'sigmoid'` | Activation dùng trong training branch |
| `use_bias` | `True` | Có tạo và cộng bias hay không |
| `weight_initializer` | `None` | Nếu None, dùng `tea_weight_initializer` |
| `bias_initializer` | `'zeros'` | Khởi tạo bias |
| `connection_initializer` | `None` | Nếu None, dùng `TruncatedNormal(mean=0.5)` |
| `connection_regularizer` | `None` | Regularizer cho connection khi training |
| `connection_constraint` | `None` | Constraint cho biến connection |
| `round_input` | `True` | Round input trong forward |
| `round_connections` | `True` | Round connection trong forward |
| `clip_connections` | `True` | Clip connection về `[0,1]` trong forward |
| `round_bias` | `True` | Round bias trước khi cộng |
| `constrain_after_train` | `True` | Được lưu vào object nhưng không được sử dụng trong `call()` |

`activation`, regularizer và constraint là các cấu hình Keras. Với C inference, thông thường cần các tham số đã huấn luyện (connections/bias), static weight và các cờ điều khiển forward; không cần tái hiện optimizer/regularizer nếu không triển khai training.

### 13.2. Các tensor được tạo trong `build()`

Với input shape `[batch, input_width]`, Tea tạo:

- `static_weights`: shape `(input_width, units)`, `trainable=False`.
- `connections`: shape `(input_width, units)`, mặc định trainable vì `add_weight()` không đặt `trainable=False`.
- `biases`: shape `(units,)`, chỉ có nếu `use_bias=True`; mặc định trainable.

`compute_output_shape()` giữ nguyên các chiều trước chiều cuối và thay chiều cuối bằng `units`. Input phải có rank tối thiểu 2.

### 13.3. Khởi tạo static weights mặc định

`tea_weight_initializer()` gán theo hàng axon:

- Hàng axon chẵn: mọi weight trong hàng là `+1`.
- Hàng axon lẻ: mọi weight trong hàng là `-1`.

Ví dụ 4 axon, 3 neuron:

```text
W = [ [ 1,  1,  1],
      [-1, -1, -1],
      [ 1,  1,  1],
      [-1, -1, -1] ]
```

Đây là initializer mặc định, không phải quy tắc bắt buộc nếu caller truyền `weight_initializer` khác.

### 13.4. Trình tự forward chính xác

Trong `call(inputs)`, code thực hiện theo thứ tự:

1. Round input nếu cấu hình yêu cầu; nếu `round_input=False`, giữ input ở training và round ở inference.
2. Lấy biến `self.connections`.
3. Round connection nếu cấu hình yêu cầu; nếu `round_connections=False`, giữ float ở training và round ở inference.
4. Clip connection về `[0,1]` nếu cấu hình yêu cầu; nếu `clip_connections=False`, giữ giá trị chưa clip ở training và clip ở inference.
5. Nhân element-wise connection đã xử lý với static weight.
6. Dot product giữa input đã xử lý và weighted connections.
7. Nếu `use_bias=True`, round bias theo cờ rồi cộng bias vào output.
8. Training: áp dụng `self.activation` (mặc định sigmoid). Inference: tạo float binary bằng điều kiện pre-activation `>= 0`.

Đặt:

- `X`: input sau xử lý;
- `C`: connection đã round/clip theo cờ;
- `W`: static weights;
- `b`: bias sau xử lý;
- `Z`: pre-activation.

Công thức:

\[
W_{eff}=C\odot W
\]

\[
Z=XW_{eff}+b \quad (\text{nếu use\_bias=True})
\]

Training:

\[
Y_{train}=activation(Z)
\]

Với mặc định sigmoid:

\[
Y_{train}=\frac{1}{1+e^{-Z}}
\]

Inference:

\[
Y_{infer,j}=\begin{cases}1,&Z_j\geq 0\\0,&Z_j<0\end{cases}
\]

**Lưu ý thứ tự:** connection được round trước rồi clip; sau đó mới nhân với static weights. Bias được round riêng và cộng sau dot product.

### 13.5. Bảng training/inference của các cờ

`tf.keras.backend.in_train_phase(x, alt)` dùng `x` trong training và `alt` trong inference. Do đó:

| Cờ | Giá trị | Training | Inference |
|---|---|---|---|
| `round_input` | True | Round input | Round input |
| `round_input` | False | Giữ float | Round input |
| `round_connections` | True | Round connection | Round connection |
| `round_connections` | False | Giữ float | Round connection |
| `clip_connections` | True | Clip `[0,1]` | Clip `[0,1]` |
| `clip_connections` | False | Giữ nguyên | Clip `[0,1]` |
| `round_bias` | True | Round bias | Round bias |
| `round_bias` | False | Giữ float | Round bias |

Với defaults của Tea, input/connection/bias đều round trong cả hai chế độ; connection được clip trong cả hai chế độ. Khác biệt quan trọng nhất giữa training và inference mặc định nằm ở activation: sigmoid so với binary threshold.

### 13.6. Quy tắc round và custom gradient

Code gọi `tf.keras.backend.round()`, không gọi trực tiếp điều kiện `value >= 0.5`. TensorFlow Round dùng quy tắc nearest integer với tie-to-even; ví dụ `0.5 -> 0`, `1.5 -> 2`, `2.5 -> 2`. Vì vậy comment trong docstring nói “>= 0.5 thành 1” chỉ là mô tả gần đúng, không hoàn toàn đúng tại điểm tie.

Trong C, cần kiểm tra/triển khai đúng semantics tie-to-even; không nên thay bằng `roundf()` mặc định nếu môi trường C làm tròn half-away-from-zero.

`@tf.RegisterGradient("CustomRound")` trả lại gradient đầu vào không thay đổi:

```python
def _const_round_grad(unused_op, grad):
    return grad
```

Đây là straight-through estimator: forward vẫn dùng giá trị đã round, nhưng gradient khi backprop đi qua Round được truyền thẳng. Nó không làm thay đổi giá trị forward.

### 13.7. Ví dụ TeaLayer tính tay

Giả sử 2 input, 2 neuron:

```text
X = [1, 0]

Static weights W = [ [ 1,  1],
                     [-1, -1] ]

Connections sau round/clip C = [ [1, 1],
                                 [1, 0] ]
```

Nhân element-wise:

```text
W_eff = C ⊙ W = [ [ 1,  1],
                  [-1,  0] ]
```

Dot product:

```text
Z = X × W_eff = [1, 0] × [ [1, 1], [-1, 0] ] = [1, 1]
```

Với bias bằng 0:

- Training sigmoid: `[0.7310586, 0.7310586]`.
- Inference threshold `Z >= 0`: `[1,1]`.

Ví dụ kiểm thử round/clip riêng:

| Giá trị | Round tie-to-even | Clip `[0,1]` |
|---:|---:|---:|
| -0.7 | -1 | 0 |
| 0.2 | 0 | 0 |
| 0.5 | 0 | 0 |
| 0.51 | 1 | 1 |
| 1.6 | 2 | 1 |

### 13.8. Các biến có mặt nhưng không ảnh hưởng forward

- `constrain_after_train`: được gán vào `self.constrain_after_train` nhưng `call()` không đọc biến này.
- `input_width`: khởi tạo bằng `None` nhưng không được cập nhật/sử dụng trong phần code này.
- `static_weights`: không trainable.

Không nên tự thêm hành vi cho hai biến đầu khi viết C nếu mục tiêu là khớp source Python.

---

## 14. Phân tích chi tiết `additivepooling.py`

**Source:** `software/tealayers/tealayer2.0/tealayer2/additivepooling.py`.

### 14.1. Khởi tạo và điều kiện shape

Constructor:

```python
AdditivePooling(
    num_classes,
    use_additive_pooling_processing=False,
    add_pool_process_max=128
)
```

Trong `build()`:

- Input rank phải từ 2 trở lên.
- `input_shape[-1] % num_classes == 0` phải đúng.
- `num_inputs` được lưu bằng số neuron ở chiều cuối.

Ví dụ 250 neuron và 10 class: mỗi class có `250 / 10 = 25` neuron.

### 14.2. Hai bước tính pooling

Nếu input rank từ 3 trở lên, trước hết code cộng theo axis 1:

```python
output = tf.keras.backend.sum(inputs, axis=1)
```

Đây là bước cộng các tick/time slices. Nếu input rank bằng 2, bước này không thực hiện.

Sau đó reshape:

```python
output = tf.reshape(
    output,
    [-1, int(self.num_inputs/self.num_classes), self.num_classes]
)
```

Rồi cộng theo trục thứ hai:

```python
output = tf.math.reduce_sum(output, 1)
```

Quy tắc chỉ số chính xác, với `N` neuron và `C` class:

\[
score_j=\sum_{k=0}^{N/C-1}x_{kC+j},\quad j=0,1,\ldots,C-1
\]

Vì vậy neuron được phân class theo stride `C`, không phải chia thành các block liên tiếp.

### 14.3. Ví dụ 10 neuron, 2 class

Input:

```text
X = [1, 0, 1, 1, 0, 1, 0, 1, 1, 0]
```

Reshape thành 5 hàng × 2 cột:

```text
[ [1, 0],
  [1, 1],
  [0, 1],
  [0, 1],
  [1, 0] ]
```

Cộng theo hàng:

```text
class 0 = x[0] + x[2] + x[4] + x[6] + x[8] = 3
class 1 = x[1] + x[3] + x[5] + x[7] + x[9] = 3
```

Output: `[3,3]`.

Với MNIST Config 1, `N=250`, `C=10`: class 0 cộng neuron `0,10,...,240`; class 1 cộng `1,11,...,241`; ...; class 9 cộng `9,19,...,249`. Mỗi class có 25 neuron.

### 14.4. Pooling khi input có tick

Ví dụ input shape `[batch, ticks, 250]`:

1. Sum tất cả ticks theo axis 1 để được `[batch,250]`.
2. Reshape thành `[batch,25,10]`.
3. Sum 25 neuron trong từng class để được `[batch,10]`.

Pooling không tự threshold đầu vào. Nếu nhận output Tea trong training thì các giá trị sigmoid float được cộng; nếu nhận output inference thì các spike 0/1 được cộng.

### 14.5. Tùy chọn scale output

Mặc định `use_additive_pooling_processing=False`, do đó code MNIST `AdditivePooling(10)` không chạy phần scale.

Nếu bật, code tìm maximum class score của từng sample, tính hệ số `add_pool_process_max / maximum`, rồi nhân toàn bộ class scores với cùng hệ số. Mặc định `add_pool_process_max=128`.

Nếu mọi class score đều bằng 0 thì phép chia tạo giá trị không hữu hạn và phép nhân 0 với hệ số vô hạn tạo NaN; code thay NaN bằng 0 bằng `tf.where`. Scale không thay đổi thứ tự giữa các class khi maximum dương, nhưng có thể thay đổi magnitude.

### 14.6. Lỗi tên method output shape

File định nghĩa `computer_output_shape`, không phải tên hook Keras chuẩn `compute_output_shape`. Không dùng method sai chính tả này để khẳng định shape inference của Keras. Shape thực tế của `call()` vẫn theo reshape/reduce_sum mô tả trên.

---

## 15. Xác nhận `mnist_sweep.py` – dữ liệu, năm cấu hình và đầu ra

**Source:** `software/mnist/mnist_sweep.py`.

### 15.1. Chuẩn bị MNIST

Code thực tế:

1. `mnist.load_data()` trả về train/test.
2. Ảnh chuyển sang `float32`.
3. Pixel chia cho 255, về `[0,1]`.
4. Label chuyển one-hot 10 chiều bằng `to_categorical(...,10)`.
5. Model input shape `(28,28,1)`.
6. `Flatten()` tạo vector 784 phần tử.

TeaLayer mặc định round input khi forward. Do đó input ảnh float `[0,1]` được biến thành spike 0/1 tại TeaLayer đầu tiên (training cũng round vì `round_input=True`).

### 15.2. Config 1

Input slices:

| Nhánh | Python slice | Chỉ số thực tế | Width |
|---|---|---|---:|
| 0 | `:256` | 0–255 | 256 |
| 1 | `176:432` | 176–431 | 256 |
| 2 | `352:608` | 352–607 | 256 |
| 3 | `528:` | 528–783 | 256 |

Mỗi nhánh qua `Tea(64)`. Concatenate theo thứ tự nhánh 0,1,2,3 tạo 256 giá trị. Tea cuối `Tea(250)` tạo 250 neuron. AdditivePooling(10) tạo 10 score, mỗi class cộng 25 neuron. OutputBus trong simulator: tọa độ `(0,2)`, `num_outputs=250`.

### 15.3. Config 2

Có 8 nhánh, nhánh `i` dùng slice `82*i : 82*i+128`:

| i | Slice | Chỉ số thực tế |
|---:|---|---|
| 0 | `0:128` | 0–127 |
| 1 | `82:210` | 82–209 |
| 2 | `164:292` | 164–291 |
| 3 | `246:374` | 246–373 |
| 4 | `328:456` | 328–455 |
| 5 | `410:538` | 410–537 |
| 6 | `492:620` | 492–619 |
| 7 | `574:702` | 574–701 |

Mỗi nhánh `Tea(32)`. Bốn nhánh đầu concatenate thành 128 rồi qua `Tea(64)`; bốn nhánh sau cũng thành 128 rồi qua `Tea(64)`. Ghép hai đầu ra thành 128 rồi qua Tea cuối `Tea(120)`. Pooling 10 class: 12 neuron/class. OutputBus `(0,3)`, 120 outputs.

**Giới hạn theo code:** các pixel 702–783 không xuất hiện trong bất kỳ input slice Config 2 nào.

### 15.4. Config 3

Input giống Config 2 (8 nhánh 128, step 82), mỗi nhánh `Tea(32)`. Bốn nhánh đầu concatenate thành 128 rồi qua `Tea(510)`; bốn nhánh sau cũng qua `Tea(510)`. Hai đầu ra được concatenate trực tiếp thành 1020 neuron. Không có TeaLayer thứ ba sau concatenate.

AdditivePooling(10): 102 neuron/class. OutputBus `(0,2)`, 1020 outputs.

### 15.5. Config 4

Hai input slices:

- `:512` → chỉ số 0–511, width 512.
- `272:` → chỉ số 272–783, width 512.

Mỗi nhánh `Tea(256)`, concatenate thành 512, rồi `Tea(510)`. Pooling 10 class: 51 neuron/class. OutputBus `(0,2)`, 510 outputs.

### 15.6. Config 5

Input slices giống Config 4. Mỗi nhánh `Tea(128)`, concatenate thành 256, rồi `Tea(120)`. Pooling 10 class: 12 neuron/class. OutputBus `(0,2)`, 120 outputs.

### 15.7. Bảng tổng hợp kiến trúc và converter

| Config | Tea stages | Số Tea layer từng stage | Input width từng nhánh stage đầu | Output width stage cuối | Số Core objects do converter tạo | OutputBus |
|---:|---:|---|---|---:|---:|---|
| 1 | 2 | 4 + 1 | 256 | 250 | 4 + 1 = 5 | `(0,2)`, 250 |
| 2 | 3 | 8 + 2 + 1 | 128 | 120 | 8 + 2 + 1 = 11 | `(0,3)`, 120 |
| 3 | 2 | 8 + 2 | 128 | 2 × 510 = 1020 | 8 + 2 = 10 | `(0,2)`, 1020 |
| 4 | 2 | 2 + 1 | 512 | 510 | 2 + 1 = 3 | `(0,2)`, 510 |
| 5 | 2 | 2 + 1 | 512 | 120 | 2 + 1 = 3 | `(0,2)`, 120 |

`Core objects` ở bảng là số object do `create_cores()` trả về với `core_coordinates=None` mặc định, không phải số stage. Một stage có thể có nhiều Core objects song song.

### 15.8. Training, predict và tạo file

- `model.compile`: categorical crossentropy, Adam, accuracy.
- `model.fit`: batch 128, epochs lấy từ CLI (mặc định 10), validation split 0.2.
- `model.evaluate`: test loss và accuracy.
- `model.predict`: tạo `test_predictions` qua đường inference của Keras.
- `x_test` reshape cố định `(10000,28,28,1)`, sau đó `(10000,784)`.
- `num_test_samples` mặc định 100; chỉ clamp nếu lớn hơn số test samples.
- Chọn cấu hình để gọi `create_cores`, phân vùng test input, gọi `create_packets`, tạo `OutputBus`, rồi `save()` JSON.
- Lưu `test_predictions` và `y_test` bằng `np.save`.

Tên đưa vào `np.save` kết thúc bằng `.txt`; NumPy thường tự thêm `.npy`, vì vậy tên file trên đĩa sẽ có dạng `..._tf_preds.txt.npy` và `..._correct_preds.txt.npy`.

---

## 16. Xác nhận `teaconversion.py` – chuyển Tea model thành Core/Neuron/Packet

**Source:** `software/rancutils/rancutils/teaconversion.py`.

### 16.1. `get_connections_and_biases(model, num_layers)`

Hàm lấy:

```python
weights = model.get_weights()
names = [weight.name for layer in model.layers for weight in layer.weights]
```

Nó tạo hai danh sách theo stage: `connections` và `biases`. Với mỗi weight/name:

- Tính `layer_id = int(name.split('/')[0].split('_')[1]) - 1`.
- Nếu phần tên sau dấu `/` có `connection`, append vào `connections[layer_id]`.
- Nếu có `bias`, append vào `biases[layer_id]`.
- Static weights có tên thành phần `weights` nên không được append vào hai danh sách này.

Converter do đó phụ thuộc vào quy ước tên layer Tea có stage index nằm ở token thứ hai sau khi split `_`, ví dụ `tea_1_1`, `tea_2`, `tea_3`. `num_layers` là số stage index được chuẩn bị.

### 16.2. Ý nghĩa tham số `create_cores`

```python
create_cores(
    model, num_layers, core_coordinates=None,
    weights=[1,-1,1,-1], num_classes=10,
    num_neurons=256, neuron_reset_type=0
)
```

- `model`: Keras model đã train.
- `num_layers`: số stage Tea mà converter phải nhóm.
- `core_coordinates`: tùy chọn tọa độ Core; nếu None, converter tự xếp các Core theo hàng.
- `weights`: danh sách synaptic weights đặt vào mỗi Neuron; mặc định `[1,-1,1,-1]`. Đây không phải tham số `static_weights` lấy từ `model.get_weights()`.
- `num_classes`, `num_neurons`: có trong signature nhưng không được sử dụng trong thân hàm hiện tại.
- `neuron_reset_type`: gán vào `Neuron.reset_mode`.

Vì vậy, `create_cores(model, 2, ...)` nghĩa là converter nhóm model thành 2 stage; nó không có nghĩa là chỉ tạo 2 Core.

### 16.3. Tọa độ Core mặc định và số Core

Nếu không truyền tọa độ, converter tạo `core_coordinates[i][j] = (j,i)`:

- Stage 0 nằm ở hàng `y=0`, các Core có `x=0,1,...`.
- Stage 1 nằm ở hàng `y=1`.
- Stage 2 nằm ở hàng `y=2`.

Số Core trong mỗi stage bằng số Tea layer có `connections` được gom vào stage đó. Kết quả cuối được flatten thành một list Core.

Vì thế Config 1 tạo 4 Core ở hàng 0 và 1 Core ở hàng 1; tổng 5. Config 2 tạo 8+2+1=11. Config 3 tạo 8+2=10.

### 16.4. Cách tạo `Core.connections`

Mỗi Keras connection matrix có shape `(input_width, units)`. Converter thực hiện:

```python
connections_constrained = np.round(connections_core)
connections_constrained = np.clip(connections_constrained, 0, 1)
connections=connections_constrained.T.astype(int).tolist()
```

Do transpose, ma trận lưu trong `Core.connections` tạo từ converter có shape `(units, input_width)` — mỗi hàng tương ứng một neuron đầu ra, các cột tương ứng axon đầu vào. Source `core.py` mô tả shape theo thứ tự `(num_axons,num_neurons)`, nhưng comment trong converter nói simulator kỳ vọng `(neurons,axons)` và code transpose ma trận; khi đọc object thực tế, hãy theo dữ liệu được tạo bởi converter.

`Core.axons` được tạo bằng:

```python
[0, 1] * int(input_width / 2)
```

Với input width chẵn như các cấu hình MNIST, danh sách có đúng `input_width` phần tử và luân phiên 0,1.

### 16.5. Static weights được ánh xạ ra sao?

Cần phân biệt hai phần:

1. Keras `static_weights`: được tạo trong Tea, mặc định có các hàng axon luân phiên toàn `+1` và `-1`.
2. RANC converter: `get_connections_and_biases()` không lấy tensor Keras có tên `weights`; nó chỉ trích `connections` và `bias`. Core được tạo với `axons=[0,1,0,1,...]`; mỗi Neuron nhận `weights` từ tham số converter, mặc định `[1,-1,1,-1]`.

Do đó, không thể nói converter copy ma trận `static_weights` vào `Core.connections`. Mã nguồn thể hiện converter dùng một encoding/pattern riêng ở `Core.axons` và `Neuron.weights`. Để chứng minh đầy đủ pattern này tương đương từng kết nối với static weight Tea trong execution, cần đối chiếu thêm logic tiêu thụ `Core.axons`, `Core.connections` và `Neuron.weights` trong simulator/hardware.

### 16.6. Tạo Neuron và ánh xạ bias

Với mỗi cột của connection matrix (mỗi output neuron), converter tạo một `Neuron`:

- `reset_potential=0`.
- `weights=weights` (mặc định `[1,-1,1,-1]`).
- `leak=int(np.round(bias_neuron))`.
- `positive_threshold=0`, `negative_threshold=0`.
- `destination_core` chứa offset tương đối đến Core ở stage sau.
- `destination_axon` là index input axon ở Core đích.
- `destination_tick=0`.
- `current_potential=0`.
- `reset_mode=neuron_reset_type`.

Điểm quan trọng: bias Keras được round rồi đặt vào trường có tên `leak` của RANC `Neuron`. Không đổi tên thành bias trong C nếu đang mô phỏng đúng schema RANC; giữ rõ nguồn dữ liệu là Tea bias và trường đích là Neuron.leak.

### 16.7. Cách xác định đích spike

Với neuron ở stage chưa phải cuối:

- Destination Core là Core cùng index `core_offset` ở stage kế tiếp.
- Converter lưu offset `(x_dest - x_source, y_dest - y_source)`.
- `destination_axon` tăng từ 0; khi đủ input width của Core đích, converter chuyển sang Core đích tiếp theo và reset axon offset.

Ví dụ Config 1:

- Stage đầu có 4 Core, mỗi Core phát 64 neuron.
- Stage sau có 1 Core với input width 256.
- Neuron từ Core 0 ánh xạ vào axon 0–63; Core 1 vào 64–127; Core 2 vào 128–191; Core 3 vào 192–255 của Core stage sau.

Với neuron thuộc stage cuối, converter đặt offset `(-core.x, 1)`. Khi cộng offset này với tọa độ Core nguồn `(x,y)`, đích tuyệt đối là `(0,y+1)`. Vì vậy OutputBus Config 1 ở `(0,2)`; Config 2 ở `(0,3)`; Config 3/4/5 ở `(0,2)`. Đây là lý do các tọa độ OutputBus trong `mnist_sweep.py` khớp với `num_layers`.

### 16.8. Giới hạn trong converter

- `num_classes` và `num_neurons` không được dùng trong hàm hiện tại.
- `layer_size` được tính nhưng không được dùng.
- Stage ID được suy ra từ tên biến weight; đổi naming có thể làm sai grouping.
- Converter mặc định cần bias list khớp với connection list; dùng Tea `use_bias=False` có thể khiến `zip()` không tạo đủ Core/Neuron như mong đợi.
- `Core.axons` pattern giả định input width chẵn; MNIST widths đều chẵn.

---

## 17. `create_packets`, `Packet`, `OutputBus` và serialization

### 17.1. Cấu trúc `Packet`

**Source:** `software/rancutils/rancutils/packet.py`.

`Packet(destination_core, destination_axon, destination_tick)` lưu:

- `destination_core`: tọa độ đích 2 chiều.
- `destination_axon`: axon nhận packet.
- `destination_tick`: tick đích.

`hardware_str()` mã hóa các trường tọa độ, axon và tick thành chuỗi bit. Với default `max_dx=max_dy=512`, `num_axons=256`, `num_ticks=16`, số bit tương ứng lần lượt là 9, 9, 8 và 4.

### 17.2. `create_packets()` hoạt động chính xác như thế nào?

Nếu không truyền `core_coordinates`, converter gán tọa độ cho input group thứ `i` là `(i,0)`.

Hàm lặp theo:

```text
packets[input_group][sample_index][axon_index]
```

Với mỗi giá trị pixel:

```python
if np.round(packet) == 1:
    Packet(
        destination_core=(input_group, 0),
        destination_axon=axon_index,
        destination_tick=0
    )
```

Chỉ giá trị round thành 1 được tạo Packet; giá trị round thành 0 không tạo object (sparse packet list). Mỗi danh sách ở `output_packets[sample_index]` gom packet từ tất cả input groups của cùng sample. Sample order được giữ nguyên.

Trong MNIST, mỗi input group là mảng shape `[num_test_samples, input_width]`; vòng lặp thứ hai duyệt theo sample. Biến code gọi là `tick_num` thực tế chạy theo hàng/sample của mảng đưa vào; mỗi Packet có `destination_tick=0`. Không nhầm `destination_tick` của Packet với index vòng lặp sample. Parser trong `simulator.py` cũng dùng `line.split(' ')` rồi chỉ nhận token đúng bằng `'0'` hoặc `'1'`; nếu token cuối còn ký tự newline thì có thể bị bỏ qua, do code không gọi `strip()` trước khi split.

Input MNIST đã chuẩn hóa `[0,1]`. `np.round()` có tie-to-even; do pixel gốc là số nguyên chia 255 nên không thể bằng chính xác 0.5. Thực tế pixel 127/255 round về 0 và 128/255 round về 1.

### 17.3. `OutputBus` thực sự làm gì?

**Source:** `software/rancutils/rancutils/output_bus.py`.

Class chỉ có:

```python
self.coordinates = coordinates
assert len(coordinates) == 2
self.num_outputs = num_outputs
```

Không có hàm nhận spike, đọc file, sum vote hay phân loại trong class này. Nó mô tả vị trí OutputBus và số lượng đầu ra mà cấu hình simulator cần biết.

### 17.4. `serialization.save()` tạo JSON

**Source:** `software/rancutils/rancutils/serialization.py`.

`save(filename, cores, packets, output_bus, indent)` gọi `encode()` rồi ghi text JSON. Object cấp cao nhất gồm đúng ba key:

```json
{
  "packets": [...],
  "output_bus": {...},
  "cores": [...]
}
```

Serializer helper:

- `np.ndarray` → `.tolist()`.
- `np.int32`/`np.int64` → `int()`.
- Object khác → `obj.__dict__`.

Do đó JSON chứa các trường của object:

- Core: `axons`, `neurons`, `connections`, `coordinates`.
- Neuron: `reset_potential`, `weights`, `leak`, `positive_threshold`, `negative_threshold`, `destination_core_offset`, `destination_axon`, `destination_tick`, `current_potential`, `reset_mode`.
- Packet: `destination_core`, `destination_axon`, `destination_tick`.
- OutputBus: `coordinates`, `num_outputs`.

`save()` chỉ serialize và ghi file; nó không khởi chạy simulator.

`load()` trong file hiện tại dựng lại `packets` và `cores`; không có parser để dựng lại OutputBus. Đây là giới hạn của hàm load đang có.

---

## 18. Đọc output simulator và đối chiếu pooling

**Source:** `software/rancutils/rancutils/simulator.py`.

### 18.1. `collect_votes_from_simulator()`

Hàm đọc file output. Mỗi dòng là output của một sample. Dòng được `split(' ')` thành các token. Với class `c`, code lấy các phần tử theo stride:

```python
individual_votes[c : len(individual_votes) : num_classes]
```

Sau đó lọc token đúng bằng `'0'` hoặc `'1'`, chuyển sang integer và sum. Mặc định `num_classes=10`.

Đây là cùng quy luật grouping strided của AdditivePooling: class 0 lấy token 0,10,20,...; class 1 lấy 1,11,21,...; v.v.

Kết quả `votes` có shape `[num_samples,num_classes]`.

### 18.2. `collect_classifications_from_simulator()`

Hàm gọi `collect_votes_from_simulator()`, sau đó chọn class có vote lớn nhất bằng argmax. Nếu có tie, `np.where(...)[0]` trả về các index trùng max và code chọn `decision[0]`, tức class có index nhỏ nhất trong các class đồng điểm. Khi `verbose=True`, tie được in ra.

Đây là phần xử lý hậu kỳ để lấy class label từ output spike. OutputBus object tự nó không thực hiện phần này.

### 18.3. So sánh TensorFlow với simulator

- TensorFlow `model.predict()` trả về 10 softmax probabilities.
- Simulator helper cộng spike thành 10 vote scores rồi argmax.
- Softmax bảo toàn thứ tự score, nên nếu mục tiêu chỉ là class index thì có thể so sánh argmax của 10 class scores trước Softmax với argmax softmax prediction.
- Không nên so sánh trực tiếp raw simulator vote magnitude với softmax probability vì chúng ở thang đo khác nhau.

Hai chỉ số cần tách biệt:

\[
Accuracy=\frac{\text{dự đoán đúng với label}}{\text{số mẫu}}\times100\%
\]

\[
Agreement=\frac{\text{class C trùng class TensorFlow}}{\text{số mẫu}}\times100\%
\]

Accuracy đánh giá đúng/sai theo ground truth; Agreement đánh giá độ tương đồng giữa hai hệ thống.

---

## 19. Reference cho triển khai C và unit tests

### 19.1. Gợi ý `TeaLayerConfig`

Config C nên tách các tham số điều khiển forward khỏi vùng nhớ chứa các tensor:

```c
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    TEA_ACT_SIGMOID = 0
} TeaActivation;

typedef struct {
    size_t input_width;
    size_t units;
    bool use_bias;
    bool round_input;
    bool round_connections;
    bool clip_connections;
    bool round_bias;
    TeaActivation activation; /* Chỉ dùng nếu triển khai training */
    bool constrain_after_train; /* Tương thích API Python; source call() không dùng */
} TeaLayerConfig;

typedef struct {
    const float *static_weights; /* input_width * units, row-major */
    float *connections;          /* input_width * units, row-major */
    const float *biases;         /* units, nếu use_bias */
} TeaLayerParameters;
```

Khi chỉ làm inference C, cần nạp đúng static weights, trained connections và biases. `round_input`, `round_connections`, `clip_connections`, `round_bias`, `use_bias` phải khớp config Python. `constrain_after_train` không có tác dụng trong forward source hiện tại.

### 19.2. Cách tính forward dạng vòng lặp

Với batch size `B`, input width `I`, units `U`:

```text
for each sample b:
    for each input i:
        x[i] = round_input_if_required(input[b][i])

    for each input i, neuron j:
        c = connection[i][j]
        c = round_if_required(c)
        c = clip_0_1_if_required(c)
        effective = c * static_weight[i][j]
        z[j] += x[i] * effective

    if use_bias:
        z[j] += round_bias_if_required(bias[j])

    if inference:
        y[j] = (z[j] >= 0) ? 1.0f : 0.0f
    else:
        y[j] = activation(z[j])
```

Trong triển khai thật cần khởi tạo `z[j]=0` trước vòng lặp input. Nếu C chỉ chạy inference, không cần backprop/custom gradient, nhưng phải giữ round/clip order chính xác.

### 19.3. Gợi ý `AdditivePoolingConfig`

```c
typedef struct {
    size_t num_classes;
    bool use_additive_pooling_processing;
    float add_pool_process_max;
} AdditivePoolingConfig;
```

Core pooling với input `[batch, units]`:

```text
for class_id in 0 .. num_classes-1:
    score[class_id] = 0
    for k in 0 .. units/num_classes-1:
        score[class_id] += input[k*num_classes + class_id]
```

Nếu có tick dimension, trước đó cộng input qua tick. Phải kiểm tra `units % num_classes == 0`.

### 19.4. Các unit test tối thiểu

| Test | Input / điều kiện | Expected |
|---|---|---|
| Input round | `0.49, 0.51` | `0,1` |
| Tie-to-even | `0.5, 1.5, 2.5` | `0,2,2` theo TensorFlow round |
| Connection round+clip | `-0.7, 0.2, 0.51, 1.6` | `0,0,1,1` |
| Static weight rows | 4 axon, 2 neuron | hàng +1, -1, +1, -1 |
| Threshold | `Z=-0.1,0,0.1` | `0,1,1` |
| Bias off | `use_bias=false` | không cộng bias |
| Bias rounding | bias `0.6` | bias dùng trong inference là `1` |
| Pooling stride | 10 spike, 2 class | `[3,3]` với ví dụ Section 14.3 |
| Pooling MNIST | 250 neuron, 10 class | 25 neuron/class, output 10 score |
| Pooling ticks | input `[B,T,250]` | sum tick trước, sau đó pooling về `[B,10]` |
| Config 1 slices | 4 vùng | `0:256`, `176:432`, `352:608`, `528:784` |
| Packet sparse | pixel round 0 / round 1 | chỉ round 1 tạo Packet |
| OutputBus | `(0,2)`, 250 | coordinate 2 chiều, num_outputs 250 |

### 19.5. Những điều không nên suy diễn

- Không coi `OutputBus` là hàm pooling hoặc bộ đếm spike; class Python chỉ lưu metadata.
- Không coi tham số thứ hai của `create_cores` là số Core.
- Không gom neuron pooling thành từng block 25 neuron liên tiếp; phải gom theo stride 10.
- Không lấy `static_weights` trong Keras rồi cho rằng converter serialize nguyên ma trận đó vào `Core.connections`.
- Không coi `constrain_after_train` là logic hoạt động nếu source `call()` không dùng nó.
- Không dùng số softmax probability để so sánh trực tiếp với vote counts của simulator.
- Không sửa input slices để dùng hết 784 pixel khi mục tiêu là tái tạo chính xác Config 2/3 của source.

### 19.6. Phạm vi còn cần kiểm chứng ở mức simulator/hardware

Các file Python đã xác định schema dữ liệu tạo ra, nhưng để xác nhận mô phỏng end-to-end và ý nghĩa phần cứng từng trường, cần đọc tiếp logic simulator/hardware tiêu thụ:

- `Core.axons` và `Core.connections`.
- `Neuron.weights`, `leak`, threshold, reset mode.
- Cách router dùng destination offset/axon/tick.
- Cách OutputBus ghi output file.
- Đơn vị thời gian/tick khi simulator chạy nhiều sample.

Đây là các câu hỏi ở tầng simulator/hardware; không còn là các câu hỏi chưa đọc của `tea.py`, `additivepooling.py`, `mnist_sweep.py`, `teaconversion.py` hay `output_bus.py`.

---

**Nguồn phân tích:** snapshot `RANC-master.zip` do người dùng cung cấp (archive root ghi commit `08ae4bdddc60c6c480708f0b9298cff798fe354f`, ngày trong archive 2024-01-22). Đường dẫn và kết luận trong tài liệu bám theo mã nguồn trong snapshot này; nếu repository thay đổi commit, cần chạy lại đối chiếu.
