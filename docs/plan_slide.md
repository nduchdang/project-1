# Plan làm slide và chia việc

Cập nhật 30/12/2026. A = nduchdang, B = hongadz (HongAnh). Bài gồm 24 slide, mỗi
người nói 12 slide, cả bài đổi người nói hai lần. Code và số liệu đã đủ; việc còn
lại là vẽ hình minh họa, dựng slide và tập nói.

## 1. Chia phần nói

| Slide | Nội dung | Người nói | Cần đọc hiểu trước |
| --- | --- | --- | --- |
| 1–4 | Kiến trúc RANC, một tick, bài toán MNIST | A | README mục "Kiến trúc mô phỏng"; `BAO_CAO_RANC_TEALAYER_MNIST.md` mục 5 |
| 5–10 | Cách đo, kiểm chứng, kết quả cấu hình gốc | B | README mục "Cách đếm"; `kiem_chung.md`; `src/profiler.c` |
| 11–16 | Axon, neuron, bit, SRAM, chiến lược | B | `bao_cao_phan_B.md` mục 3, 4; `src/core_controller.c` |
| 17–20 | Tile, compute unit | A | README mục "Tile và compute unit"; `src/tile_engine.c` |
| 21–24 | Quét chéo, cấu hình cuối, kết luận | A | `results/README.md` mục "Kết hợp các thay đổi"; `scripts/sweep_combo.py` |

## 2. Nội dung từng slide

Slide setup có hình minh họa, nói rõ đổi gì, giữ gì, đo gì. Slide kết quả lấy câu
kết luận làm tiêu đề, một đồ thị, một dòng giải thích, một dòng ghi workload.

| Slide | Ý chính hoặc tiêu đề | Hình, đồ thị |
| --- | --- | --- |
| 1 | Bìa, mục lục | – |
| 2 | RANC là lưới core nhỏ, gửi nhau spike 0/1; mỗi core 256 axon × 256 neuron | cần vẽ: một core |
| 3 | Mỗi tick: load → compute → store → gửi spike | cần vẽ: luồng một tick |
| 4 | Ảnh MNIST → 5 core → 10 chữ số; mỗi tick quét 2.816 dòng, chỉ 506 dòng có neuron | cần vẽ: sơ đồ 5 core |
| 5 | Config + model + ảnh → simulator → CSV → đồ thị | cần vẽ: sơ đồ khối |
| 6 | Cấu hình gốc: lưới 4 × 3, 256 × 256, 9 bit, SRAM 11.776 byte | bảng tham số trong README |
| 7 | Bộ đếm load, compute, store, packet đặt ở đâu | cần vẽ: core có điểm đo |
| 8 | 1 chu kỳ/dòng đọc, 1/axon trên mỗi compute unit, 1/dòng ghi, 2 điều khiển; lấy core chậm nhất | bảng trong README |
| 9 | Tin được: 66.050 chu kỳ/tick đúng công thức 2.4; khớp Python 2.500.000 spike | `docs/kiem_chung.md` |
| 10 | Load và store chiếm 68% số bit | `results/plots/baseline_share.svg` |
| 11 | Setup: axon, neuron 64 → 1024, model ngẫu nhiên | cần vẽ: bảng nối to dần |
| 12 | Neuron tăng 16 lần thì số lần đọc SRAM tăng 16 lần | `results/plots/axons.svg`, `neurons.svg` |
| 13 | Setup: 9 → 16 bit; SRAM 4 → 64 KB | cần vẽ: một dòng SRAM |
| 14 | Dưới 11,5 KB không nạp được model; quét dòng trống mới là chỗ tốn | `results/plots/bits.svg`, `sram.svg`; `results/sram_fit.csv` |
| 15 | Setup: chỉ đọc dòng có neuron, chỉ ghi điện thế | cần vẽ: SRAM trước và sau |
| 16 | Lưu lượng SRAM giảm 10,9 lần, nhưng chu kỳ chỉ giảm 2% | `results/plots/strategy_mem.svg`, `strategy_cycles.svg` |
| 17 | Setup: cắt bảng nối thành tile 8 → 256, bỏ tile không có spike, 1 compute unit | cần vẽ: cắt tile từng bước |
| 18 | Tile 8 × 8 đọc ít hơn 23% nhưng tốn chu kỳ hơn tile lớn 21% | `results/arch/tile_bits.svg`, `tile_cycles.svg` |
| 19 | Setup: 1 → 32 compute unit, tile 32 × 32 | cần vẽ: nhiều neuron tính cùng lúc |
| 20 | 32 compute unit nhanh hơn 15,4 lần, không phải 32 lần | `results/arch/cu_speedup.svg` |
| 21 | Setup: quét chéo 264 cấu hình | bảng tham số quét |
| 22 | Chọn tile 32 × 32, 8 compute unit | `results/combo/pareto.svg` |
| 23 | 10.000 ảnh: SRAM giảm 11,8 lần, chu kỳ giảm 9,7 lần, vẫn đúng 92,19% | `results/combo/final.csv`, `steps_sram.svg`, `steps_cycles.svg` |
| 24 | Kết luận, hạn chế | `BAO_CAO_RANC_TEALAYER_MNIST.md` mục 10 |

## 3. Câu hỏi dễ gặp

- **Vì sao slide 12 không dùng model MNIST?** Model cần đủ 256 axon và 250 neuron
  trong một core nên không chạy được với 64 hay 128. Ở cấu hình gốc, số dòng đọc
  chỉ phụ thuộc kích thước core, không phụ thuộc trọng số.
- **SRAM lớn hơn có tốn hơn không?** Không. Giữ 256 dòng thì 16 KB và 64 KB cho số
  đếm như nhau. Chi phí tăng khi quét cả những dòng trống.
- **Vì sao SRAM giảm nhiều mà không nhanh hơn?** Thời gian chủ yếu là compute ở
  core lớn nhất (250 neuron × 256 axon), hai chiến lược đọc/ghi không giảm phần này.
- **Vì sao 32 compute unit không nhanh gấp 32?** Load và store vẫn làm lần lượt.
- **Vì sao chọn 8 compute unit mà không phải 32?** Đồ thị chưa tính chi phí phần
  cứng. Nhóm giả định tối đa 8 compute unit và 1 KB bộ đệm tile mỗi core, rồi lấy
  cấu hình nhanh nhất. Có thể đổi giả định này trong `scripts/sweep_combo.py`.
- **9,7 lần đến từ đâu?** Riêng 8 compute unit góp 5,6 lần, tức là nhờ thêm phần
  cứng. Bỏ qua phần thừa góp khoảng 1,7 lần.
- **Chu kỳ có phải số đo thật không?** Không, đây là mô hình: không pipeline, không
  tính trễ mạng.

## 4. Việc tiếp theo

| Thứ tự | Việc | Người làm |
| --- | --- | --- |
| 1 | Đọc plan này, chốt hoặc đổi phần nói | A, B |
| 2 | Đọc hiểu phần của mình, chạy lại script tương ứng | A: `sweep_arch.py`, `sweep_combo.py`; B: `sweep.py` |
| 3 | Vẽ hình slide 2, 3, 4, 17, 19 | A |
| 4 | Vẽ hình slide 5, 7, 11, 13, 15 | B |
| 5 | Dựng slide theo cùng một khuôn | mỗi người phần mình |
| 6 | Soát chéo số liệu, tập nói, bấm giờ | A, B |

Nếu thiếu thời gian, chuyển slide 11–14 xuống phụ lục trước.
