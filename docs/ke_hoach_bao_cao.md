# Kế hoạch viết báo cáo đồ án

Cập nhật 23/12/2026. File này trả lời ba câu: báo cáo gồm những phần nào, mỗi
phần lấy số liệu ở đâu, và còn phải làm gì. Kết quả chi tiết nằm ở các tài liệu
được link, không chép lại ở đây. Khi có thay đổi thì sửa bảng ở mục 3, 4, 5.

## 1. Báo cáo cần chứng minh điều gì

> Khi thay đổi kích thước và chiến lược của kiến trúc RANC, số phép toán và số
> lần load / store / compute thay đổi như thế nào, và vì sao?

Bốn ý chính, mỗi ý có số liệu ở mục 4:

1. Simulator C chạy đúng: output giống RANC gốc, và đạt 92,19% trên 10.000 ảnh MNIST.
2. Ở cấu hình gốc, bộ nhớ là chi phí lớn nhất: load và store chiếm 68% số bit.
3. Kích thước (axon, neuron, bit, SRAM, tile, compute unit) làm chi phí đổi theo quy luật giải thích được bằng công thức.
4. Chọn chiến lược hợp lý giảm lưu lượng SRAM 11,8 lần mà output không đổi.

## 2. Việc cần làm trước tiên: gộp nhánh `t34-compute-tile`

Nhánh này chưa có trên GitHub, mới ở dạng file `t34-compute-tile.bundle` (trong
thư viện của project). Trong tài liệu này, nguồn ghi **(t34)** chỉ có sau khi
gộp. Lệnh gộp, chạy trong PowerShell ở thư mục project-1:

```powershell
git fetch "$HOME\Downloads\t34-compute-tile.bundle" t34-compute-tile:t34-compute-tile
git push -u origin t34-compute-tile
```

Sau đó mở PR vào `main`. Nhánh dựa trên đúng `main` hiện tại (b27cd11). Ngày 23/12
đã build nhánh này trên Windows ở một bản clone riêng: `make test` qua hết.

Plan N01–N11 trong [báo cáo tiến độ](bao_cao_tien_do.md) được viết khi chưa thấy
nhánh này. Sau khi gộp, trạng thái đổi như sau:

| Mã | Trạng thái sau khi gộp | Phần còn lại |
| --- | --- | --- |
| N01 sửa lỗi bơm trùng packet | Xong. Đo lại: `PKT_SEND` = 35.540; `--first 500` đúng 88/100 | – |
| N02 điền bảng 8.3, ghi rõ số packet | Xong | – |
| N06 `axon_scan = active` | Xong | – |
| N07 quét compute unit | Xong, có cả tile | – |
| N04 đối chiếu Python | Một phần: `scripts/ref_model.py` khớp cả 2.500.000 spike | Chưa có `mnist_sweep.py` và output TensorFlow trong repo |
| N09 sơ đồ mapping, slide | Một phần: có sơ đồ ở mục 5.1 của báo cáo TeaLayer | Slide |
| N10 bỏ số liệu 12,5% cũ | Một phần: `kiem_chung.md` đã sửa | README, `bao_cao_phan_B.md` |
| N03, N05, N08, N11 | Chưa làm | Xem mục 5 |

## 3. Dàn ý báo cáo

Dùng [BAO_CAO_RANC_TEALAYER_MNIST.md](BAO_CAO_RANC_TEALAYER_MNIST.md) làm **bản
báo cáo chính**, rồi đưa nội dung [bao_cao_phan_B.md](bao_cao_phan_B.md) vào
chương 3, 4 và 5. Như vậy mỗi số chỉ nằm ở một nơi. Cột "Phụ trách" là đề xuất
theo phân công cũ (A = nduchdang, B = hongadz).

| Chương | Câu hỏi cần trả lời | Nguồn đã có | Còn thiếu | Phụ trách |
| --- | --- | --- | --- | --- |
| 1. Giới thiệu | Vì sao cần đo RANC? Phạm vi đến đâu? | Báo cáo chính, mục 1 | Nêu câu hỏi ở mục 1 file này | A+B |
| 2. Cơ sở lý thuyết | Neuron spiking, core RANC và TeaLayer hoạt động ra sao? | [TeaLayer_Analysis.md](TeaLayer_Analysis.md) mục 4 và 13; báo cáo chính, mục 2 và 3 | Phần neuron spiking; hình một core; trích dẫn bài báo RANC | A |
| 3. Thiết kế simulator | Mỗi tick chạy gì? Một dòng CSRAM có gì? Đổi tham số ở đâu? | [README](../README.md): "Kiến trúc mô phỏng", "Cách đếm"; báo cáo chính, mục 4 và 5 | Hình luồng một tick | B |
| 4. Cách đo và kiểm chứng | Đếm thế nào? Vì sao tin được số đếm? | [kiem_chung.md](kiem_chung.md); [bao_cao_phan_B.md](bao_cao_phan_B.md) mục 1 | Định nghĩa chu kỳ mô phỏng **(t34)** | B |
| 5. Kết quả | Chi phí nằm ở đâu? Thay đổi ra sao? | Mục 4 của file này | Thống nhất workload (R2) | A+B |
| 6. Thảo luận, hạn chế | Kết quả đúng trong điều kiện nào? | Mục 6 của file này | – | A+B |
| 7. Kết luận | Trả lời câu hỏi ở chương 1 | Bốn ý ở mục 1 | Viết sau cùng | A+B |
| Phụ lục | Chạy lại bằng lệnh nào? | [README](../README.md); báo cáo chính, phụ lục A | – | B |

Chương 5 đi từ tổng thể đến chi tiết:

1. **5.1 Độ đúng:** accuracy, đối chiếu với RANC gốc và Python.
2. **5.2 Cấu hình gốc:** chi phí theo nhóm, theo core, theo từng khối.
3. **5.3 Đổi kích thước:** axon, neuron, độ rộng bit, SRAM.
4. **5.4 Đổi tile và compute unit (t34).**
5. **5.5 Đổi chiến lược:** thêm từng chiến lược một để thấy đóng góp riêng.
6. **5.6 Cấu hình kết hợp** trên 10.000 ảnh.

## 4. Bảng số liệu và nguồn

"Đã chạy lại" là chạy lại ngày 23/12/2026 trên nhánh t34, ra đúng số trong bảng.

| Mục | Kết quả | Workload | Nguồn | Đã chạy lại |
| --- | --- | --- | --- | --- |
| 5.1 | Đúng 9.219/10.000 = 92,19% | 10.000 ảnh | [kết quả 10.000 ảnh](../results/mnist_trained_eval_10000/README.md) | Có |
| 5.1 | Khác Python 0/2.500.000 spike | 10.000 ảnh | `scripts/ref_model.py` **(t34)** | Có |
| 5.1 | Giống RANC gốc từng byte | 7 input | [kiem_chung.md](kiem_chung.md) mục 1 | Các file golden, qua `make test` |
| 5.2 | Load 34,0%, store 34,0%, compute 30,6%, truyền packet 1,3% (theo bit) | 10.000 ảnh | [summary.csv](../results/mnist_trained_eval_10000/summary.csv) | Có |
| 5.2 | Số đo sau từng khối và từng core | 10.000 ảnh | [báo cáo tiến độ](bao_cao_tien_do.md) mục 2 | Tổng: có. Từng khối: chưa |
| 5.3 | Đổi axon, neuron, độ rộng bit | model ngẫu nhiên, 20 tick | [benchmark.csv](../results/benchmark.csv), [axons](../results/plots/axons.svg), [neurons](../results/plots/neurons.svg), [bits](../results/plots/bits.svg) | Chưa |
| 5.3 | SRAM 8 KB không nạp được; 16 và 64 KB cùng đúng 97/100 | 100 ảnh | [báo cáo tiến độ](bao_cao_tien_do.md) mục 3.2 | Có |
| 5.4 | 32 compute unit nhanh hơn 15,4 lần | 100 ảnh | `results/arch/compute_sweep.csv` **(t34)** | Có |
| 5.4 | Tile 8×8 đọc SRAM ít hơn 23% khi bỏ qua vùng trống | 100 ảnh | `results/arch/tile_sweep.csv` **(t34)** | Có |
| 5.5 | `used` + `potential` còn 9,5% load + store | 1.000 ảnh | [báo cáo tiến độ](bao_cao_tien_do.md) mục 3.1 | Có |
| 5.6 | Giảm 9,7 lần chu kỳ, 11,8 lần bit SRAM | 10.000 ảnh | Báo cáo chính, mục 9.4 **(t34)** | Có |

### Đóng góp của từng thay đổi (dùng cho 5.5 và 5.6)

Đo ngày 23/12 trên 100 ảnh đầu, model đã huấn luyện, nhánh t34. Mỗi dòng thêm một
thay đổi vào dòng trước. Output của cả sáu lần chạy giống hệt nhau.

| Cấu hình | Chu kỳ mô phỏng | Bit SRAM đọc + ghi | Bit compute |
| --- | ---: | ---: | ---: |
| Gốc | 6.737.100 | 211.402.752 | 95.102.934 |
| + `row_scan=used` | 6.579.204 | 37.986.432 | 32.663.634 |
| + `writeback=potential` | 6.579.204 | 19.457.724 | 32.663.634 |
| + tile 32×32 | 6.757.704 | 19.457.724 | 32.663.634 |
| + `axon_scan=active` | 3.885.404 | 17.814.716 | 23.995.952 |
| + 8 compute unit | 696.166 | 17.814.716 | 23.995.952 |

- **Lưu lượng SRAM** giảm chủ yếu nhờ `used` và `potential`.
- **Chu kỳ** giảm chủ yếu nhờ 8 compute unit (5,6 lần), tức là nhờ thêm phần
  cứng. Riêng các chiến lược chỉ giảm chu kỳ khoảng 1,7 lần. Báo cáo cần nói rõ
  điều này, không ghi chung là "tối ưu nhanh hơn 9,7 lần".

## 5. Việc còn lại

Thứ tự là thứ tự nên làm. P0 là bắt buộc để nộp, P1 làm nếu còn thời gian. Chưa
ghi ngày vì chưa có hạn nộp.

| Mã | Ưu tiên | Việc | Xong khi | Thay cho | Cần trước |
| --- | --- | --- | --- | --- | --- |
| R1 | P0 | Gộp `t34-compute-tile` vào `main` | `make test` trên `main` qua hết | N01, N02, N06, N07 | – |
| R2 | P0 | Chuyển `demo.py` và nhóm chiến lược của `sweep.py` sang model đã huấn luyện, vẽ lại hai đồ thị `strategy_*.svg` | Đồ thị khớp mục 5.5; `used` + `potential` khoảng 9,5% | N03 | R1 |
| R3 | P0 | Đưa bảng đóng góp ở mục 4 vào script quét, xuất CSV và đồ thị | Một lệnh ra đúng sáu dòng của bảng | – | R1 |
| R4 | P0 | Gộp `bao_cao_phan_B.md` vào báo cáo chính theo dàn ý mục 3; bỏ các chỗ ghi 12,5% trong README và phần B | Mỗi số chỉ nằm ở một nơi | N10 | R2, R3 |
| R5 | P0 | Vẽ hai hình: một core RANC và luồng một tick; chép sơ đồ mapping sang chương 3 | Mỗi hình có số thứ tự và được nhắc trong bài | N09 | – |
| R6 | P0 | Viết chương 1, 2, 6, 7 và danh mục tài liệu tham khảo | Bốn ý ở mục 1 đều có số liệu chứng minh | – | R4 |
| R7 | P0 | Kiểm tra lần cuối: clone mới, build, test, ASan/UBSan trên Linux, chạy các lệnh ở phụ lục | Đạt hết danh sách ở mục 7 | N11 | R6 |
| R8 | P0 | Làm slide từ các hình và bảng của báo cáo | Mỗi số trong slide có trong báo cáo | N09 | R6 |
| R9 | P1 | Đưa `mnist_sweep.py` và dự đoán TensorFlow vào repo | Người khác tái lập được mức khớp 10.000/10.000 | N04 | – |
| R10 | P1 | Xuất `stages.csv` (số đo từng khối, từng link router) | Tổng hop các link = `PKT_HOP` | N05 | R1 |
| R11 | P1 | Thêm số ảnh, số ảnh đúng, trạng thái vào `benchmark.csv` | Mỗi dòng tự mô tả được workload | N08 | R2 |

Thí nghiệm E4 trong plan gốc (đổi lưới core, đo NoC, mức P2) chưa làm. Nếu không
đủ thời gian thì đưa vào hướng phát triển.

## 6. Những điều phải ghi rõ trong báo cáo

- **Chu kỳ là mô hình**, không phải số đo trên chip hay RTL. Mô hình không tính
  pipeline, trễ hay tắc nghẽn của NoC.
- **Accuracy khác với mức khớp.** 92,19% là so với nhãn thật; 100% là so với Python.
- **Đối chiếu Python là tính lại từ file model.** Kết quả so với TensorFlow mới chỉ
  được ghi lại trong README của lần chạy, chưa có file để kiểm tra.
- **Số packet:** 1.541.670 là packet đầu vào; tính cả spike của neuron là 3.572.129.
- **Workload của từng bảng.** Accuracy 97% (100 ảnh), 92,60% (1.000 ảnh) và 92,19%
  (10.000 ảnh) là cùng một model. Chỉ dùng 92,19% làm kết quả cuối.
- **`skip_idle_cores = 1` làm đổi output**, nên không tính là một chiến lược tối ưu.
- **Đếm bit không phải là đo năng lượng.**

## 7. Kiểm tra trước khi nộp

- [ ] Mỗi bảng và hình có đơn vị, workload, cấu hình và cấu hình gốc để so sánh.
- [ ] Mỗi số tìm được trong một file CSV và có lệnh chạy lại.
- [ ] Không còn số liệu của model tổng hợp ở phần kết quả MNIST.
- [ ] Mọi điểm ở mục 6 đã được nhắc trong bài.
- [ ] Mọi link và hình mở được từ GitHub.
- [ ] Clone mới, `make && make test` qua hết.
- [ ] Tên, mã số sinh viên, mẫu bìa đúng yêu cầu của trường.

## 8. Tài liệu liên quan

| Tài liệu | Dùng để |
| --- | --- |
| [README](../README.md) | Build, chạy, tham số cấu hình, cách đếm |
| [BAO_CAO_RANC_TEALAYER_MNIST.md](BAO_CAO_RANC_TEALAYER_MNIST.md) | Bản báo cáo chính |
| [bao_cao_phan_B.md](bao_cao_phan_B.md) | Kết quả đo phần B, sẽ gộp vào bản chính (R4) |
| [bao_cao_tien_do.md](bao_cao_tien_do.md) | Trạng thái 43 task và số đo sau từng khối |
| [kiem_chung.md](kiem_chung.md) | Bằng chứng simulator và số đếm đúng |
| [TeaLayer_Analysis.md](TeaLayer_Analysis.md) | Phân tích TeaLayer và AdditivePooling |
| [Nhận xét kết quả](../results/README.md) | Giải thích các đồ thị quét tham số |
| [ke_hoach_cap_nhat.xlsx](ke_hoach_cap_nhat.xlsx) | Bản Excel của plan N01–N11 (trước khi có nhánh t34) |
